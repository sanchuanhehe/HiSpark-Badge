/**
 * @file
 * @brief 在面板任务中处理异步事件和双板会话超时。
 * @ingroup wireless
 */
#include "radio.h"
#include "radio_sdk.h"
#include "card.h"
#include "epd.h"
#include "soc_osal.h"
#include <string.h>

/** @brief 从启用协议栈到断开连接的会话阶段。 */
enum link_phase { BOOT, STARTING, OFFLINE, IDLE, LISTENING, SCANNING, SCAN_STOP,
                  CHOOSING, CONNECTING, PAIRING, NEGOTIATING, DISCOVERING, CLIENT, SERVER, CLOSING };
static const char *const phase_name[] = {"boot","starting","offline","idle","listening","scanning","scan-stop",
    "choose-peer","connecting","pairing","mtu","discover","client","server","closing"};
/** @brief 客户端同一时刻最多等待一笔读或写确认。 */
enum operation { NO_REQUEST, READING, WRITING };
enum { NO_CONN = 0xffff, MAX_PEERS = 24, QUEUE_SIZE = 16 };
static enum link_phase phase;
static enum operation pending;
static uint16_t conn = NO_CONN, remote_handle, service_start, service_end;
static bool finding_property;
static badge_address_t candidates[MAX_PEERS], peer, saved_peer;
static unsigned count, selected;
static bool have_card, outgoing, truncated;
static uint32_t sequence;
static uint64_t deadline, poll_at, flash_until;
static unsigned flash;
static card_transfer_t transfer;
static card_frame_t tx;

/* SDK 回调只复制数据。按键、AT、连接生命周期及面板刷新均在面板任务上串行执行。 */
static radio_event_t queue[QUEUE_SIZE];
static unsigned head, tail;
static bool overflow, missed_scan_result;

void radio_enqueue(const radio_event_t *e)
{
    unsigned long flags = osal_irq_lock();
    unsigned next = (tail + 1) % QUEUE_SIZE;
    /* 发现结果可以重收，给停止应答和连接事件预留四个槽。 */
    if ((e->kind == R_PRESENCE || e->kind == R_FOUND) &&
        (tail + QUEUE_SIZE - head) % QUEUE_SIZE >= QUEUE_SIZE - 5) {
        if (e->kind == R_FOUND) missed_scan_result = true;
    } else if (next != head) { queue[tail] = *e; tail = next; }
    else if (e->kind != R_FOUND) overflow = true;
    else missed_scan_result = true;
    osal_irq_restore(flags);
}

static bool dequeue(radio_event_t *e)
{
    unsigned long flags = osal_irq_lock();
    bool present = head != tail;
    if (present) { *e = queue[head]; head = (head + 1) % QUEUE_SIZE; }
    osal_irq_restore(flags);
    return present;
}

static bool same_peer(const badge_address_t *a, const badge_address_t *b)
{
    return a->type == b->type && !memcmp(a->addr, b->addr, sizeof(a->addr));
}

/** @brief 只有 IDLE 持有后台无线资源。串行停旧再开新，分享期间按地址错开收发窗口。 */
enum background { QUIET, SHARING, BROWSING };
/** @brief 必须等待异步结果，防止重用旧句柄。 */
enum transition { READY, ENABLING, DISABLING };
static enum background background;
static enum transition transition;
static enum radio_command deferred = RADIO_STATUS;
static uint8_t wanted = PRESENCE_OFF, announced;
static bool browsing, fault, next_scan;
static uint64_t share_until, slice_until, ack_due, retry_at;
static unsigned stop_failures;
static people_t nearby;
static badge_address_t sources[PEOPLE_MAX];
static uint64_t seen[PEOPLE_MAX];

static uint32_t short_id(const badge_address_t *a)
{
    uint32_t id = 2166136261U ^ a->type;
    for (unsigned i = 0; i < sizeof(a->addr); ++i) id = (id ^ a->addr[i]) * 16777619U;
    return id;
}

static void observe(const radio_event_t *e, uint64_t now)
{
    if (!browsing || background != BROWSING || e->argument >= PRESENCE_OFF ||
        same_peer(&radio_address, &e->addr)) return;
    unsigned i = 0;
    while (i < nearby.count && !same_peer(&sources[i], &e->addr)) ++i;
    if (i == PEOPLE_MAX) {
        if (!nearby.full) { nearby.full = true; ++nearby.revision; }
        return;
    }
    if (i == nearby.count || nearby.people[i].state != e->argument) {
        if (i == nearby.count) ++nearby.count;
        sources[i] = e->addr;
        nearby.people[i] = (person_t){.id = short_id(&e->addr), .state = (uint8_t)e->argument};
        ++nearby.revision;
    }
    seen[i] = now;
}

static void expire(uint64_t now)
{
    if (wanted != PRESENCE_OFF && now >= share_until) wanted = PRESENCE_OFF;
    unsigned n = 0;
    for (unsigned i = 0; i < nearby.count; ++i) {
        if (now - seen[i] >= 12000) continue;
        if (i != n) {
            sources[n] = sources[i]; seen[n] = seen[i]; nearby.people[n] = nearby.people[i];
        }
        ++n;
    }
    if (n != nearby.count) {
        nearby.count = n; nearby.full = false; ++nearby.revision;
    }
}

void radio_share(unsigned state, uint64_t now)
{
    if (state > PRESENCE_OFF) return;
    wanted = (uint8_t)state;
    share_until = now + 45 * 60000;
}

void radio_browse(bool on)
{
    browsing = on;
    if (!on) {
        nearby.count = 0; nearby.full = false; ++nearby.revision;
        memset(sources, 0, sizeof(sources));
        memset(nearby.people, 0, sizeof(nearby.people));
    }
}

unsigned radio_selected(void) { return wanted; }
const people_t *radio_people(void)
{
    bool unavailable = phase == OFFLINE || fault;
    uint32_t id = short_id(&radio_address);
    if (nearby.unavailable != unavailable || nearby.self != id) {
        nearby.unavailable = unavailable; nearby.self = id; ++nearby.revision;
    }
    return &nearby;
}

static void halt_background(uint64_t now)
{
    transition = DISABLING;
    ack_due = now + 2000;
    bool ok = background == SHARING ? radio_sdk_stop_advertising() : radio_sdk_stop_scan();
    if (!ok) ack_due = now + 500;
}

static void background_event(const radio_event_t *e, uint64_t now)
{
    bool tx_mode = background == SHARING;
    if (e->kind == (tx_mode ? R_ADVERT_OFF : R_SCAN_OFF)) {
        if (e->status) { fault = true; return; }
        background = QUIET; transition = READY; stop_failures = 0; fault = false;
        osal_printk("[presence] %s off\r\n", tx_mode ? "share" : "scan");
    } else if (transition == ENABLING && e->kind == (tx_mode ? R_ADVERT : R_SCAN_ON)) {
        transition = READY;
        fault = e->status != 0;
        if (fault) { background = QUIET; retry_at = now + 3000; }
        else slice_until = now + (tx_mode ? 670 : 1100) +
                           ((short_id(&radio_address) ^ (uint32_t)now) % 401);
        osal_printk("[presence] %s state=%u result=%x\r\n", tx_mode ? "share" : "scan",
                    (unsigned)announced, (unsigned)e->status);
    }
}

static void background_tick(uint64_t now)
{
    if (transition != READY) {
        if (now < ack_due) return;
        fault = true;
        if (++stop_failures > 3) {
            /* 停止应答丢失时不复用句柄，保留迟到的停止应答恢复路径。 */
            osal_printk("[presence] stop unconfirmed; reset if persistent\r\n");
            deferred = RADIO_STATUS;
            ack_due = UINT64_MAX;
        } else halt_background(now);
        return;
    }
    if (deferred != RADIO_STATUS) {
        if (background != QUIET) { halt_background(now); return; }
        enum radio_command cmd = deferred;
        deferred = RADIO_STATUS;
        radio_command(cmd, now);
        return;
    }
    bool share = wanted != PRESENCE_OFF;
    if (background == SHARING) {
        if (!share || announced != wanted || (browsing && now >= slice_until)) halt_background(now);
        return;
    }
    if (background == BROWSING) {
        if (!browsing || (share && now >= slice_until)) halt_background(now);
        return;
    }
    if (!share && !browsing) { fault = false; retry_at = 0; return; }
    if (now < retry_at) return;
    bool scan = browsing && (!share || next_scan);
    announced = wanted;
    bool ok = scan ? radio_sdk_scan(true) : radio_sdk_share(announced);
    next_scan = !scan;
    if (!ok) { fault = true; retry_at = now + 3000; return; }
    background = scan ? BROWSING : SHARING;
    transition = ENABLING;
    ack_due = now + 2000;
}

static void print_address(const badge_address_t *a)
{
    osal_printk("%02x:%02x:%02x:%02x:%02x:%02x", a->addr[0], a->addr[1], a->addr[2],
               a->addr[3], a->addr[4], a->addr[5]);
}

static void report(void)
{
    osal_printk("[sle] %s local=", phase_name[phase]); print_address(&radio_address);
    if (phase == CHOOSING && count) {
        osal_printk(" candidate %u/%u=", selected + 1, count); print_address(&candidates[selected]);
    } else if (conn != NO_CONN) {
        osal_printk(" peer="); print_address(&peer);
        osal_printk(" code=%04u offset=%u", (unsigned)(transfer.invitation % 10000), transfer.offset);
    }
    osal_printk(" selected=%u background=%u transition=%u nearby=%u fault=%u", (unsigned)wanted,
                (unsigned)background, (unsigned)transition, nearby.count, (unsigned)fault);
    if (have_card) { osal_printk(" saved="); print_address(&saved_peer); }
    osal_printk("\r\n");
}

static void idle(void)
{
    phase = IDLE; conn = NO_CONN; pending = NO_REQUEST; remote_handle = 0;
    finding_property = false; service_start = 0; service_end = 0;
    outgoing = false; deadline = 0; poll_at = 0;
    transfer_reset(&transfer);
}

static void stop(const char *why, uint64_t now)
{
    osal_printk("[sle] %s\r\n", why);
    if (phase == SCANNING || phase == SCAN_STOP || phase == LISTENING) {
        if (phase == LISTENING) radio_sdk_stop_advertising();
        else if (phase == SCANNING) (void)radio_sdk_stop_scan();
        phase = CLOSING; deadline = now + 2000;
        return;
    }
    if (conn != NO_CONN || phase == CONNECTING) {
        radio_sdk_disconnect(&peer);
        phase = CLOSING; deadline = now + 2000; pending = NO_REQUEST;
    } else idle();
}

static void save(uint64_t now)
{
    epd_save_peer(transfer.incoming);
    saved_peer = peer; have_card = true;
    flash = 2; flash_until = now + 2000;
    osal_printk("[sle] received 5000 bytes, CRC OK, peer="); print_address(&peer); osal_printk("\r\n");
}

static void choose(uint64_t now)
{
    peer = candidates[selected]; outgoing = true; phase = CONNECTING; deadline = now + 15000;
    if (!radio_sdk_connect(&peer)) stop("connect failed", now);
}

static bool begin_write(void)
{
    pending = WRITING;
    return radio_sdk_write(conn, remote_handle, &tx);
}

static void read_later(uint64_t now, unsigned delay)
{
    pending = NO_REQUEST;
    poll_at = now + delay;
}

static bool server_request(const radio_event_t *e, uint64_t now)
{
    bool allowed = phase == SERVER && e->conn == conn && !e->status;
    bool write = e->kind == R_SERVER_WRITE;
    card_frame_t reply;
    enum transfer_phase before = transfer.phase;
    bool ok = allowed && (write ? transfer_server_write(&transfer, badge_pixels, &e->frame)
                                : transfer_server_read(&transfer, badge_pixels, &reply));
    bool sent = radio_sdk_reply(e, ok, write ? NULL : &reply);
    if (!allowed) return true;
    if (!ok || !sent) return false;
    if (before == TRANSFER_EMPTY && transfer.phase == TRANSFER_WAIT) {
        deadline = now + 60000; report();
        osal_printk("[sle] invitation: check code, A accept / B decline\r\n");
    } else if (transfer.phase == TRANSFER_ACTIVE) deadline = now + 10000;
    else if (transfer.phase == TRANSFER_COMPLETE) {
        save(now);
        /* 等发起方收到最后写响应并断开。 */
        deadline = now + 2000;
    }
    return true;
}

static bool event(const radio_event_t *e, uint64_t now)
{
    if (e->kind == R_ENABLED && phase == STARTING) {
        if (e->status || !radio_sdk_service()) phase = OFFLINE;
        return true;
    }
    if (e->kind == R_SERVICE && phase == STARTING) {
        if (e->status) phase = OFFLINE;
        else idle();
        report();
        return true;
    }
    if (e->kind == R_PRESENCE) {
        if (phase == IDLE) observe(e, now);
        return true;
    }
    if (phase == IDLE && background != QUIET &&
        (e->kind == R_ADVERT || e->kind == R_ADVERT_OFF || e->kind == R_SCAN_ON || e->kind == R_SCAN_OFF)) {
        background_event(e, now);
        return true;
    }
    if (e->kind == R_FOUND && phase == SCANNING && !same_peer(&radio_address, &e->addr)) {
        for (unsigned i = 0; i < count; ++i) if (same_peer(&candidates[i], &e->addr)) return true;
        if (count < MAX_PEERS) candidates[count++] = e->addr;
        else truncated = true;
        return true;
    }
    if (phase == CLOSING && conn == NO_CONN && !outgoing &&
        (e->kind == R_ADVERT_OFF || e->kind == R_SCAN_OFF)) { idle(); return true; }
    if (e->kind == R_ADVERT) return phase != LISTENING || !e->status;
    if (e->kind == R_SCAN_ON) return phase != SCANNING || !e->status;
    if (e->kind == R_SCAN_OFF && phase == SCAN_STOP) {
        if (e->status) { stop("scan stop failed", now); return true; }
        if (!count) {
            osal_printk("[sle] no peer; open receiver then retry\r\n");
            idle();
            return true;
        }
        phase = CHOOSING; deadline = now + 60000;
        if (count == 1 && !truncated) choose(now);
        else { report(); osal_printk("[sle] right: next, A: invite selected address\r\n"); }
        return true;
    }
    if (e->kind == R_CONNECTED) {
        if (conn == e->conn && same_peer(&peer, &e->addr)) return true;
        if ((phase != CONNECTING || !same_peer(&peer, &e->addr)) && phase != LISTENING) {
            radio_sdk_disconnect(&e->addr); return true;
        }
        peer = e->addr; conn = e->conn; phase = PAIRING; deadline = now + 15000;
        if (e->argument == BADGE_PAIRED) {
            phase = outgoing ? NEGOTIATING : SERVER;
            return !outgoing || radio_sdk_mtu(conn);
        }
        return !outgoing || e->argument == BADGE_PAIRING || radio_sdk_pair(&peer);
    }
    if (e->kind == R_LOST && same_peer(&peer, &e->addr) &&
        ((conn != NO_CONN && conn == e->conn) || phase == CONNECTING || phase == CLOSING)) {
        if (phase == CLIENT && pending == WRITING && tx.bytes[1] == CARD_COMMIT)
            osal_printk("[sle] final receipt unknown; invite again to confirm both copies\r\n");
        osal_printk("[sle] disconnected reason=%x\r\n", (unsigned)e->status); idle(); return true;
    }
    if (e->kind == R_SERVER_WRITE || e->kind == R_SERVER_READ) return server_request(e, now);
    if (conn == NO_CONN || conn != e->conn) return true;
    switch (e->kind) {
        case R_PAIRED:
            if (phase != PAIRING || !same_peer(&peer, &e->addr)) return true;
            if (e->status) return false;
            phase = outgoing ? NEGOTIATING : SERVER;
            return !outgoing || radio_sdk_mtu(conn);
        case R_MTU:
            if (phase != NEGOTIATING) return true;
            if (e->status || e->argument < CARD_FRAME + 8) return false;
            phase = DISCOVERING;
            return radio_sdk_discover(conn);
        case R_SERVICE_RANGE:
            if (phase != DISCOVERING || finding_property) return true;
            if (!e->handle || e->argument < e->handle || service_start) return false;
            service_start = e->handle; service_end = e->argument;
            return true;
        case R_SERVICES_DONE:
            if (phase != DISCOVERING || finding_property) return true;
            if (e->status || !service_start) return false;
            finding_property = true;
            return radio_sdk_find_property(conn, service_start, service_end);
        case R_PROPERTY:
            if (phase == DISCOVERING && finding_property) {
                if (e->argument < service_start || e->argument > service_end) return false;
                if (remote_handle && remote_handle != e->argument) return false;
                remote_handle = e->argument;
            }
            return true;
        case R_DISCOVERED:
            if (phase != DISCOVERING) return true;
            if (e->status || !finding_property || !remote_handle) return false;
            phase = CLIENT; deadline = now + 60000;
            if (!sequence) {
                sequence = (uint32_t)now;
                for (unsigned i = 0; i < sizeof(radio_address.addr); ++i)
                    sequence = (sequence ^ radio_address.addr[i]) * 16777619U;
            }
            if (++sequence == 0) ++sequence;
            transfer_invite(&transfer, sequence, &tx); report();
            return begin_write();
        case R_WRITTEN:
            if (phase != CLIENT || pending != WRITING) return true;
            if (e->status || e->handle != remote_handle) return false;
            if (tx.bytes[1] == CARD_COMMIT) {
                if (!transfer_commit_ack(&transfer)) return false;
                save(now); stop("exchange complete", now);
            } else read_later(now, 0);
            return true;
        case R_READ:
            if (phase != CLIENT || pending != READING) return true;
            /* 同一连接只有一个在途读。缺省句柄由当前请求关联，显式错柄必须拒绝。 */
            if (e->status || (e->handle && e->handle != remote_handle) ||
                !transfer_client_read(&transfer, badge_pixels, &e->frame, &tx)) {
                osal_printk("[sle] invalid read handle=%u expected=%u size=%u\r\n",
                            e->handle, remote_handle, e->frame.size);
                return false;
            }
            if (transfer.phase == TRANSFER_DECLINED) { stop("peer declined", now); return true; }
            if (!tx.size) { read_later(now, 350); return true; }
            deadline = now + 10000;
            return begin_write();
        default: return true;
    }
}

void radio_tick(uint64_t now)
{
    if (phase == BOOT && now >= 5000) {
        phase = STARTING; deadline = now + 15000;
        if (!radio_sdk_enable()) { phase = OFFLINE; report(); }
    }
    unsigned long flags = osal_irq_lock();
    bool lost = overflow; overflow = false;
    if (missed_scan_result) { truncated = true; missed_scan_result = false; }
    if (lost) head = tail;
    osal_irq_restore(flags);
    if (lost) {
        if (phase == STARTING) phase = OFFLINE;
        else if (phase != OFFLINE && phase != BOOT) stop("event queue full; retry", now);
    }
    radio_event_t e;
    for (unsigned i = 0; i < QUEUE_SIZE && dequeue(&e); ++i) {
        if (!event(&e, now)) {
            osal_printk("[sle] event=%u status=%x\r\n", (unsigned)e.kind, (unsigned)e.status);
            stop("protocol or SDK error", now);
        }
    }
    expire(now);
    if (phase == IDLE) { background_tick(now); return; }
    if (phase == BOOT || phase == OFFLINE) return;
    if (now >= deadline) {
        if (phase == SCANNING) {
            phase = SCAN_STOP; deadline = now + 2000;
            if (!radio_sdk_stop_scan()) stop("scan stop failed", now);
        } else if (phase == STARTING) { phase = OFFLINE; report(); }
        else if (phase == CLOSING) idle();
        else {
            osal_printk("[sle] timeout phase=%s offset=%u\r\n", phase_name[phase], transfer.offset);
            stop("session expired", now);
        }
        return;
    }
    if (phase == CLIENT && pending == NO_REQUEST && now >= poll_at) {
        pending = READING;
        if (!radio_sdk_read(conn, remote_handle)) stop("read failed", now);
    }
}

bool radio_engaged(void)
{
    return deferred != RADIO_STATUS ||
           (phase != BOOT && phase != STARTING && phase != OFFLINE && phase != IDLE);
}

void radio_command(enum radio_command cmd, uint64_t now)
{
    if (cmd == RADIO_STATUS) { report(); return; }
    if (cmd == RADIO_PEER) { if (have_card) epd_request(PAGE_PEER); report(); return; }
    if (cmd == RADIO_B) {
        deferred = RADIO_STATUS;
        if (phase == SERVER && transfer_decide(&transfer, false)) {
            flash = 4; flash_until = now + 1500; deadline = now + 2000;
            osal_printk("[sle] declined\r\n");
        } else if (phase != IDLE && phase != BOOT && phase != OFFLINE && phase != STARTING && phase != CLOSING)
            stop("cancelled", now);
        return;
    }
    if (phase == SERVER && (cmd == RADIO_ACCEPT || cmd == RADIO_A) && transfer_decide(&transfer, true)) {
        deadline = now + 10000; osal_printk("[sle] accepted\r\n"); return;
    }
    if (phase == CHOOSING) {
        if (cmd == RADIO_RIGHT || cmd == RADIO_NEXT) { selected = (selected + 1) % count; report(); }
        else if (cmd == RADIO_A || cmd == RADIO_INVITE) choose(now);
        return;
    }
    if (phase != IDLE) { report(); return; }
    if (background != QUIET && (cmd == RADIO_LISTEN || cmd == RADIO_RIGHT ||
        cmd == RADIO_INVITE || cmd == RADIO_A)) {
        if (deferred == RADIO_STATUS && stop_failures <= 3) deferred = cmd;
        return;
    }
    if (cmd == RADIO_LISTEN || cmd == RADIO_RIGHT) {
        phase = LISTENING; deadline = now + 60000;
        if (!radio_sdk_advertise()) stop("announce failed", now);
    } else if (cmd == RADIO_INVITE || cmd == RADIO_A) {
        count = 0; selected = 0; truncated = false;
        phase = SCANNING; deadline = now + 2200;
        if (!radio_sdk_scan(false)) stop("seek failed", now);
    }
    report();
}

unsigned radio_led(uint64_t now)
{
    if (now < flash_until) return flash;
    if ((phase == SERVER || phase == CLIENT) && transfer.phase == TRANSFER_WAIT) {
        /* 两端各自循环相同的四种颜色序列，长停顿后起读；无需时钟同步。 */
        static const unsigned colors[] = {1, 2, 4, 7};
        unsigned slot = (unsigned)(now % 3600) / 500;
        if (slot >= 4 || now % 3600 % 500 >= 350) return 0;
        return colors[(transfer.invitation >> (slot * 2)) & 3];
    }
    if (phase == LISTENING) return 1;
    if ((phase == SERVER || phase == CLIENT) && transfer.phase == TRANSFER_ACTIVE) return 3;
    return 0;
}

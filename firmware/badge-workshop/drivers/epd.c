/**
 * @file
 * @brief 维护待显示页、发送快照及上一次成功画面。上电后重建双 RAM。
 * @ingroup display
 */
#include "epd.h"
#include "epd_waveform.h"
#include "board_io.h"
#include "card.h"
#include <stdbool.h>
#include <string.h>

/** @brief 单次刷新从冷启动到休眠断电的内部阶段。 */
enum phase { OFF, POWER_WAIT, RESET_LOW, RESET_HIGH, SOFT_RESET, LOAD_OTP,
             WRITE_PLANE, PARTIAL_LUT, PARTIAL_POWER, WRITE_WINDOW, REFRESH, WARM, DISCHARGE, DRAIN, SLEEP_WAIT };
enum { SIDE = 200, STRIDE = SIDE / 8, FRAME_BYTES = SIDE * STRIDE, BURST = 100,
       BUSY_LIMIT_MS = 10000, FULL_INTERVAL_MS = 5000, PARTIAL_INTERVAL_MS = 300,
       FAULT_COOLDOWN_MS = 180000, TRIAL_INTERVAL_MS = 180000, BURST_REST_MS = 2000,
       CLEAN_IDLE_MS = 3000, SOFT_COUNT = 4, SOFT_AREA = SIDE * SIDE * 4 / 5,
       FAST_BYTES = FRAME_BYTES * 3 / 4,
       RAPID_MS = 450, INPUT_VALID_MS = 1000,
       PARTIAL_LIMIT = 5, ARM_MS = 5000, IDLE_MS = 400,
       TRIAL_IDLE_MS = 80, DISCHARGE_MS = 1000, PULSE_TPA = 9 };
static enum phase phase;
static bool pending, has_last, saw_busy, peer_saved, have_page, force_full, diagnostic;
static uint64_t deadline, next_full, next_refresh, retry_at;
/* 故障和实验限制独立于可被新页面替换的普通整刷排队。 */
static uint64_t fault_until, trial_floor, cleanup_at, burst_after;
/* 接收名片保持逻辑方向。待显示、在途、已显示三页均以屏幕扫描顺序存储。 */
static uint8_t peer_pixels[FRAME_BYTES], wanted[FRAME_BYTES];
static uint8_t buffers[2][FRAME_BYTES];
static uint8_t *shown = buffers[0], *frame = buffers[1];
/* 每行 25 位标记自上次快照以来被写过的字节。忙时只能累加，不能丢掉先前变化。 */
static uint32_t changed[SIDE];
static bool composing, ui_page, peer_page;
static unsigned ui_rows;
static unsigned offset, plane, partial_count;
static epd_refresh_t info;
static bool spi_error, armed, pulse_used;
static enum epd_wave requested_wave;
static uint64_t arm_until, last_input, rapid_until;
static bool automatic, ui_in_flight, interactive_page;
#if BADGE_ENABLE_CLEAN_FAST
static bool clean_armed, clean_used, clean_temp;
#endif

const char *epd_profile_name(enum epd_profile profile)
{
    switch (profile) {
        case EPD_QUALITY: return "QUALITY";
        case EPD_CLEAN_FAST: return "CLEAN_FAST";
        case EPD_FAST: return "FAST";
        case EPD_TURBO: return "TURBO";
        default: return "unknown";
    }
}

void epd_input(uint64_t now)
{
    rapid_until = last_input && now - last_input <= RAPID_MS ? now + INPUT_VALID_MS : 0;
    last_input = now;
    interactive_page = true;
}

static uint64_t started, stage_started;

bool epd_transfer_pending(void)
{
    return phase == WRITE_PLANE || phase == WRITE_WINDOW;
}

epd_refresh_t epd_refresh_info(void) { return info; }

static unsigned index_of(unsigned x, unsigned y)
{
    return (SIDE - 1 - y) * STRIDE + x;
}

static uint32_t columns_mask(unsigned x, unsigned length)
{
    return ((1U << length) - 1U) << x;
}

static void write_rows(unsigned x, unsigned y, unsigned bytes, unsigned rows,
                       const uint8_t *data, unsigned stride)
{
    for (unsigned row = 0; row < rows; ++row) {
        uint8_t *dst = wanted + index_of(x, y + row);
        const uint8_t *src = data + row * stride;
        if (memcmp(dst, src, bytes) == 0) continue;
        memcpy(dst, src, bytes);
        changed[y + row] |= columns_mask(x, bytes);
    }
}

/* 矩形的左右边界以字节为单位，上下边界以逻辑行为单位，均含端点。 */
enum { MAX_WINDOWS = 8, WINDOW_COST = 14 };
/** @brief 不重叠窗口，包含边界。 */
typedef struct {
    unsigned left; /**< 首字节列。 */
    unsigned right; /**< 末字节列。 */
    unsigned top; /**< 逻辑首行。 */
    unsigned bottom; /**< 逻辑末行。 */
} rect_t;
static rect_t regions[MAX_WINDOWS];
static unsigned region;
static epd_stats_t stats;
static bool fast_requested, full_only;
static uint64_t queued_at;

static unsigned rect_bytes(rect_t r)
{
    return (r.right - r.left + 1) * (r.bottom - r.top + 1);
}

/* 交换后，备用页只在上次刷过的窗口中可能落后。保留窗口直至下一次真正发起传输。 */
static rect_t stale[MAX_WINDOWS];
static unsigned stale_count;

static unsigned compare_candidates(void)
{
    unsigned compared = 0;
    for (unsigned y = 0; y < SIDE; ++y) {
        uint32_t bits = changed[y];
        while (bits) {
            unsigned x = (unsigned)__builtin_ctz(bits);
            unsigned i = index_of(x, y);
            if (wanted[i] == shown[i]) changed[y] &= ~(1U << x);
            ++compared;
            bits &= bits - 1;
        }
    }
    return compared;
}

static void snapshot(void)
{
    /* 以最新待显示页为准，同时补齐上次交换后落后的部分。失败、初始和整刷走全量。 */
    if (!info.partial) {
        memcpy(frame, wanted, FRAME_BYTES);
        info.copy_bytes = FRAME_BYTES;
    } else {
        for (unsigned k = 0; k < stale_count; ++k) {
            rect_t r = stale[k];
            for (unsigned y = r.top; y <= r.bottom; ++y)
                changed[y] |= columns_mask(r.left, r.right - r.left + 1);
        }
        for (unsigned y = 0; y < SIDE; ++y) {
            uint32_t bits = changed[y];
            while (bits) {
                unsigned i = index_of((unsigned)__builtin_ctz(bits), y);
                if (frame[i] != wanted[i]) {
                    frame[i] = wanted[i];
                    ++info.copy_bytes;
                }
                bits &= bits - 1;
            }
        }
    }
    memset(changed, 0, sizeof(changed));
}

static void commit_frame(void)
{
    uint8_t *old = shown;
    shown = frame;
    frame = old;
    if (info.partial) {
        stale_count = info.windows;
        memcpy(stale, regions, stale_count * sizeof(*stale));
    } else {
        stale[0] = (rect_t){0, STRIDE - 1, 0, SIDE - 1};
        stale_count = 1;
    }
    has_last = true;
}

static bool dirty(unsigned x, unsigned y)
{
    return (changed[y] & (1U << x)) != 0;
}

/* 分别沿行、列寻找空带。只在节省的数据超过重设窗口的 14 字节时分开。 */
static unsigned bands(bool columns, rect_t out[MAX_WINDOWS])
{
    unsigned count = 0;
    for (unsigned a = 0; a < (columns ? STRIDE : SIDE); ++a) {
        unsigned lo = SIDE, hi = 0;
        for (unsigned b = 0; b < (columns ? SIDE : STRIDE); ++b) {
            if (!(columns ? dirty(a, b) : dirty(b, a))) continue;
            if (lo == SIDE) lo = b;
            hi = b;
        }
        if (lo == SIDE) continue;
        rect_t line = columns ? (rect_t){a, a, lo, hi} : (rect_t){lo, hi, a, a};
        if (count == 0) { out[count++] = line; continue; }
        rect_t *last = &out[count - 1];
        rect_t both = *last;
        if (line.left < both.left) both.left = line.left;
        if (line.right > both.right) both.right = line.right;
        if (line.top < both.top) both.top = line.top;
        if (line.bottom > both.bottom) both.bottom = line.bottom;
        if (count < MAX_WINDOWS && rect_bytes(both) > rect_bytes(*last) + rect_bytes(line) + WINDOW_COST)
            out[count++] = line;
        else *last = both;
    }
    return count;
}

static unsigned cost(const rect_t *list, unsigned n)
{
    unsigned bytes = n * WINDOW_COST;
    for (unsigned i = 0; i < n; ++i) bytes += rect_bytes(list[i]);
    return bytes;
}

static bool difference(void)
{
    rect_t alternate[MAX_WINDOWS];
    unsigned n = bands(false, regions);
    if (!n) return false;
    unsigned m = bands(true, alternate);
    if (cost(alternate, m) < cost(regions, n)) {
        n = m;
        memcpy(regions, alternate, n * sizeof(rect_t));
    }
    rect_t box = regions[0];
    for (unsigned i = 1; i < n; ++i) {
        if (regions[i].left < box.left) box.left = regions[i].left;
        if (regions[i].right > box.right) box.right = regions[i].right;
        if (regions[i].top < box.top) box.top = regions[i].top;
        if (regions[i].bottom > box.bottom) box.bottom = regions[i].bottom;
    }
    /* 先比较优化后的窗口，避免相距很远的两个点被算成整屏。
     * 仅在普通交互中自动升级。显式连刷保留原来的大面积回退策略。 */
    unsigned bytes = cost(regions, n) - n * WINDOW_COST;
    bool fast = fast_requested || (!armed && bytes >= FAST_BYTES);
    if (fast) box = (rect_t){0, STRIDE - 1, 0, SIDE - 1};
    if (fast || rect_bytes(box) + WINDOW_COST <= cost(regions, n)) {
        regions[0] = box;
        n = 1;
    }
    region = 0;
    info = (epd_refresh_t){
        .partial = true, .fast = fast, .windows = n, .count = partial_count,
        .x = box.left * 8, .y = box.top, .width = (box.right - box.left + 1) * 8,
        .height = box.bottom - box.top + 1, .pixels = (cost(regions, n) - n * WINDOW_COST) * 8
    };
    return true;
}

static bool clean_due(void)
{
    return force_full || !has_last || partial_count >= PARTIAL_LIMIT || stats.area >= SIDE * SIDE;
}

/* 只允许在软阈值后的静置窗口内显式申请，不能替代硬清理。 */
bool epd_clean_trial(uint64_t now)
{
#if BADGE_ENABLE_CLEAN_FAST
    if (phase != OFF || pending || armed || composing || clean_armed || clean_used ||
        !clean_temp || !cleanup_at || now >= cleanup_at || now < trial_floor ||
        stats.retry || stats.stopped || diagnostic || clean_due()) return false;
    clean_armed = true;
    return true;
#else
    (void)now;
    return false;
#endif
}

bool epd_burst(bool enable, uint64_t now)
{
    if (!enable) {
        armed = false;
        rapid_until = last_input = 0;
#if BADGE_ENABLE_CLEAN_FAST
        clean_armed = false;
#endif
        return true;
    }
    if (armed || phase != OFF || composing || pending || cleanup_at || clean_due() || full_only ||
        stats.stopped || stats.blocked || now < next_refresh || now < burst_after || now < fault_until) return false;
    requested_wave = EPD_STANDARD;
    armed = true;
    arm_until = now + ARM_MS;
    return true;
}

bool epd_trial(enum epd_wave wave, uint64_t now)
{
    if ((wave != EPD_OTP2 && wave != EPD_PULSE9) || (wave == EPD_PULSE9 && pulse_used) ||
        partial_count || armed || !epd_burst(true, now)) return false;
    requested_wave = wave;
    return true;
}

epd_stats_t epd_stats(uint64_t now)
{
    epd_stats_t result = stats;
    bool maintenance = cleanup_at && !pending;
    result.pending = pending || maintenance;
    result.burst = armed;
    result.wave = armed ? requested_wave : EPD_STANDARD;
    result.rail = phase != OFF;
    uint64_t earliest = next_refresh;
    result.wait_reason = "rest";
    if (maintenance && cleanup_at > earliest) {
        earliest = cleanup_at;
        result.wait_reason = clean_due() ? "clean-hard" : "clean-idle";
    }
    if ((maintenance || retry_at || clean_due() || diagnostic || full_only) && next_full > earliest) {
        earliest = next_full;
        result.wait_reason = partial_count >= PARTIAL_LIMIT ? "clean-count" :
                             stats.area >= SIDE * SIDE ? "clean-area" : maintenance ? "clean-idle" : "full";
    }
    if (fault_until > now) { earliest = fault_until; result.wait_reason = "fault-cooldown"; }
    if (stats.stopped) result.wait_reason = "retry-exhausted";
    else if (stats.blocked) result.wait_reason = "temperature";
    else if (!result.pending) result.wait_reason = result.rail ? "active" : "idle";
    else if (result.rail) result.wait_reason = "in-flight";
    else if (earliest <= now) result.wait_reason = "ready";
    result.wait_ms = result.pending && earliest > now ? (unsigned)(earliest - now) : 0;
    return result;
}

void epd_temperature(bool known, int celsius)
{
#if BADGE_ENABLE_CLEAN_FAST
    clean_temp = known && celsius >= 20 && celsius <= 30;
    if (!clean_temp) clean_armed = false;
#endif
    stats.blocked = known && (celsius < 0 || celsius > 50);
    full_only = known && (celsius < 15 || celsius > 35);
    if (full_only) armed = false;
    retry_at = 0;
}

static bool prepare(uint64_t now)
{
    /* 清理只跟随成功显示的帧。相同请求不会续时，真实输入优先于软清理。 */
    bool maintenance = !pending && cleanup_at && now >= cleanup_at;
    if (composing || (!pending && !maintenance) || stats.blocked || stats.stopped ||
        now < fault_until || now < next_refresh || now < retry_at) return false;
    bool clean = maintenance || clean_due();
    if (clean && now < next_full) { retry_at = next_full; return false; }
    unsigned compared = clean ? 0 : compare_candidates();
    if (!clean && !difference()) {
        pending = fast_requested = false;
        ++stats.skipped;
        if (!cleanup_at || now < cleanup_at) return false;
        clean = maintenance = true;
    }
    if (clean || diagnostic || full_only || (!info.fast && info.pixels > FAST_BYTES * 8)) {
        armed = false;
        if (phase == WARM) return false;
        if (now < next_full) { retry_at = next_full; return false; }
        info = (epd_refresh_t){.width = SIDE, .height = SIDE, .count = partial_count};
    }
    info.profile = !info.partial ? EPD_QUALITY :
                   (armed && !info.fast ? EPD_TURBO : EPD_FAST);
#if BADGE_ENABLE_CLEAN_FAST
    if (clean_armed && maintenance && !clean_due() && clean_temp && now >= trial_floor) {
        info.profile = EPD_CLEAN_FAST;
        clean_used = true;
    }
    clean_armed = false;
#endif
    ui_in_flight = ui_page && interactive_page;
    info.warm = phase == WARM;
    info.wave = armed ? requested_wave : EPD_STANDARD;
    if (info.wave == EPD_PULSE9) pulse_used = true;
    if (!armed) requested_wave = EPD_STANDARD;
    info.compare_bytes = compared;
    snapshot();
    if (maintenance) queued_at = cleanup_at - CLEAN_IDLE_MS;
    info.queue_ms = now > queued_at ? (unsigned)(now - queued_at) : 0;
    cleanup_at = retry_at = 0;
    fast_requested = force_full = pending = false;
    return true;
}

static void transfer(bool data, const uint8_t *bytes, unsigned len)
{
    if (spi_error) return;
    board_epd_line(EPD_DC, data);
    board_epd_line(EPD_SELECT, false);
    uint64_t t = board_epd_us();
    spi_error = !board_epd_bytes(bytes, len);
    info.spi_us += (unsigned)(board_epd_us() - t);
    if (!spi_error) info.bytes += len;
    board_epd_line(EPD_SELECT, true);
}

static void command(uint8_t code, const uint8_t *data, unsigned length)
{
    transfer(false, &code, 1);
    if (length) transfer(true, data, length);
}

static void write_lut_tail(const uint8_t lut[159])
{
    command(0x3F, lut + 153, 1);
    command(0x03, lut + 154, 1);
    command(0x04, lut + 155, 3);
    command(0x2C, lut + 158, 1);
}

static void update(uint8_t control)
{
    command(0x22, &control, 1);
    command(0x20, NULL, 0);
}

static void select_plane(void)
{
    command(0x4E, (const uint8_t[]){0}, 1);
    command(0x4F, (const uint8_t[]){199, 0}, 2);
    command(plane == 0 ? 0x24 : 0x26, NULL, 0);
    offset = 0;
}

/** @brief X 按字节递增，Y 从窗口底行递减。地址区间包含两个端点。 */
static void select_window(void)
{
    rect_t r = regions[region];
    uint8_t first = r.left, last = r.right, row = r.bottom;
    command(0x44, (const uint8_t[]){first, last}, 2);
    command(0x45, (const uint8_t[]){row, 0, r.top, 0}, 4);
    command(0x4E, &first, 1);
    command(0x4F, (const uint8_t[]){row, 0}, 2);
    command(0x24, NULL, 0);
    offset = 0;
}

static void start_refresh(uint64_t now)
{
    /* OTP2 首帧测温、加载和上电。后续只重载模式 2。
     * 0x0C 仅执行已加载的外部波形，不能置 bit4 覆盖波形表。 */
    uint8_t sequence = info.partial ? 0xCF : 0xC7;
    if (info.wave == EPD_OTP2) sequence = info.warm ? 0x1C : 0xFC;
    if (info.wave == EPD_PULSE9) sequence = 0x0C;
    update(sequence);
    info.start_ms = (unsigned)(now - stage_started);
    stage_started = now;
    saw_busy = board_epd_busy();
    phase = REFRESH;
    deadline = now + BUSY_LIMIT_MS;
}

static void power_off(void)
{
    board_epd_line(EPD_POWER, false);
    board_epd_line(EPD_RESET, false);
    board_epd_line(EPD_SELECT, false);
    board_epd_line(EPD_DC, false);
    armed = false;
    automatic = false;
    phase = OFF;
}

static enum epd_result abort_refresh(uint64_t now, enum epd_result reason)
{
    power_off();
    has_last = false;
    rapid_until = last_input = 0;
    fault_until = now + FAULT_COOLDOWN_MS;
    cleanup_at = retry_at = 0;
    partial_count = 0;
    info.total_ms = (unsigned)(now - started);
    stats.last_error = reason;
    ++stats.errors;
    /* 恢复只允许一次冷启动，连续失败锁住供电，等用户再次请求。 */
    stats.stopped = stats.retry;
    stats.retry = !stats.stopped;
    if (!pending) queued_at = now;
    pending = true;
    return reason;
}

const char *epd_timeout_detail(enum epd_result result)
{
    switch (result) {
        case EPD_TIMEOUT_RESET_HIGH:      return "stage=RESET_HIGH busy=1 wait=low";
        case EPD_TIMEOUT_SOFT_RESET:      return "stage=SOFT_RESET busy=1 wait=low";
        case EPD_TIMEOUT_LOAD_OTP:        return "stage=LOAD_OTP busy=1 wait=low";
        case EPD_TIMEOUT_REFRESH_ASSERT:  return "stage=REFRESH busy=0 wait=high";
        case EPD_TIMEOUT_REFRESH_RELEASE: return "stage=REFRESH busy=1 wait=low";
        case EPD_TIMEOUT_PARTIAL_LUT:     return "stage=PARTIAL_LUT busy=1 wait=low";
        case EPD_TIMEOUT_PARTIAL_POWER:   return "stage=PARTIAL_POWER busy=1 wait=low";
        case EPD_TIMEOUT_DISCHARGE:       return "stage=DISCHARGE busy=1 wait=low";
        default: return NULL;
    }
}

void epd_save_peer(const uint8_t pixels[5000])
{
    memcpy(peer_pixels, pixels, sizeof(peer_pixels));
    peer_saved = true;
    epd_request(PAGE_PEER);
}

static void queue_page(void)
{
    interactive_page = false;
#if BADGE_ENABLE_CLEAN_FAST
    clean_armed = false;
#endif
    if (pending || (cleanup_at && clean_due())) ++stats.merged;
    if (stats.stopped) stats.stopped = stats.retry = false;
    fast_requested = false;
    queued_at = board_epd_us() / 1000;
    have_page = pending = true;
    retry_at = 0; /* 后来的小范围修改可以替换正在等整刷间隔的页面。 */
}

bool epd_ui_current(void) { return ui_page && !composing; }
bool epd_peer_current(void) { return peer_page; }

bool epd_ui_block(unsigned x, unsigned y, unsigned width, unsigned height,
                  const uint8_t *pixels, unsigned stride, bool last)
{
    if (!pixels || !width || !height || x >= SIDE || y >= SIDE ||
        width > SIDE - x || height > SIDE - y || ((x | width) & 7U) || stride < width / 8)
        return false;
    /* 切回 UI 时，首帧必须完整覆盖旧页面。LVGL 单任务同步绘制，块之间不切页。 */
    if (!ui_page) {
        if (y == 0) ui_rows = 0;
        if (x || width != SIDE || y != ui_rows || last != (y + height == SIDE)) return false;
        ui_rows += height;
    }
    composing = true;
    write_rows(x / 8, y, width / 8, height, pixels, stride);
    if (last) {
        composing = diagnostic = peer_page = false;
        ui_page = true;
        queue_page();
    }
    return true;
}

void epd_request(enum epd_page page)
{
    switch (page) {
        case PAGE_CARD: write_rows(0, 0, STRIDE, SIDE, badge_pixels, STRIDE); break;
        case PAGE_PEER:
            if (!peer_saved) return;
            write_rows(0, 0, STRIDE, SIDE, peer_pixels, STRIDE);
            break;
        case PAGE_WHITE: case PAGE_BLACK:
            for (unsigned y = 0; y < SIDE; ++y) changed[y] = columns_mask(0, STRIDE);
            memset(wanted, page == PAGE_WHITE ? 0xFF : 0, FRAME_BYTES);
            break;
        default: return;
    }
    ui_page = composing = false;
    peer_page = page == PAGE_PEER;
    diagnostic = page == PAGE_WHITE || page == PAGE_BLACK;
    queue_page();
}

bool epd_patch(unsigned x, unsigned y, unsigned width, unsigned height,
               const uint8_t *pixels, size_t length)
{
    if (!have_page || composing || !pixels || x >= SIDE || y >= SIDE || !width || !height ||
        width > SIDE - x || height > SIDE - y) return false;
    unsigned pitch = (width + 7) / 8;
    if (length != pitch * height) return false;
    for (unsigned row = 0; row < height; ++row) {
        changed[y + row] |= columns_mask(x / 8, (x + width + 7) / 8 - x / 8);
        for (unsigned col = 0; col < width; ++col) {
            uint8_t *dst = wanted + index_of((x + col) / 8, y + row);
            uint8_t mask = 0x80U >> ((x + col) % 8);
            if (pixels[row * pitch + col / 8] & (0x80U >> (col % 8))) *dst |= mask;
            else *dst &= (uint8_t)~mask;
        }
    }
    ui_page = diagnostic = peer_page = false;
    queue_page();
    return true;
}

void epd_fast_frame(void)
{
    if (!have_page) return;
    if (!pending) queue_page();
    fast_requested = true;
}

void epd_force_full(void)
{
    if (!have_page) return;
    force_full = true;
    queue_page();
}

/* 每个通过 BUSY 检查的物理更新只提交一次。连刷结束的断电不再产生帧。 */
static enum epd_result complete(uint64_t now)
{
    commit_frame();
    stats.retry = stats.stopped = false;
    if (info.profile == EPD_CLEAN_FAST) {
        /* 候选清理不记整刷成功，也不抵扣历史残影。强制回到标准波形。 */
        next_full = now + TRIAL_INTERVAL_MS;
        if (!pending) queued_at = now;
        force_full = pending = true;
    } else if (info.partial) {
        ++stats.partial;
        ++partial_count;
        stats.area += info.pixels;
        if (info.wave != EPD_STANDARD) next_full = trial_floor;
        /* 软阈值后停手清理，硬阈值后下一次更新必须整刷。请求不改计时。 */
        if (partial_count >= SOFT_COUNT || stats.area >= SOFT_AREA)
            cleanup_at = now + CLEAN_IDLE_MS;
    } else {
        ++stats.full;
        stats.area = partial_count = 0;
        next_full = now + FULL_INTERVAL_MS;
        trial_floor = now + TRIAL_INTERVAL_MS;
    }
    info.count = partial_count;
    info.total_ms = (unsigned)(now - started);
    return EPD_SHOWN;
}

static void sleep_panel(uint64_t now, enum phase wait)
{
    command(0x10, (const uint8_t[]){1}, 1);
    phase = wait;
    deadline = now + (info.partial ? 100 : 20);
}

/* 只有同一轮快速操作已有下一张不同页面时才保留初始化。
 * 比较在途快照，A→B→A、后台列表更新和诊断命令不会触发自动连刷。 */
static bool next_interaction(uint64_t now)
{
    if (!interactive_page || !ui_page || !pending || composing || !rapid_until ||
        now > rapid_until || full_only || stats.blocked || force_full || diagnostic ||
        fast_requested || now < burst_after) return false;
    return memcmp(wanted, frame, FRAME_BYTES) != 0;
}

static enum epd_result advance(uint64_t now)
{
    bool busy;
    switch (phase) {
        case OFF:
            if (now >= arm_until) armed = false;
            if (!prepare(now)) return EPD_IDLE;
            started = now;
            board_epd_line(EPD_SELECT, true);
            board_epd_line(EPD_RESET, true);
            board_epd_line(EPD_POWER, true);
            phase = POWER_WAIT; deadline = now + 20;
            break;
        case POWER_WAIT:
            if (now < deadline) break;
            board_epd_line(EPD_RESET, false);
            phase = RESET_LOW; deadline = now + 10;
            break;
        case RESET_LOW:
            if (now < deadline) break;
            board_epd_line(EPD_RESET, true);
            phase = RESET_HIGH; deadline = now + 10;
            break;
        case RESET_HIGH:
            if (now < deadline) break;
            if (board_epd_busy()) {
                if (now < deadline + BUSY_LIMIT_MS) break;
                return abort_refresh(now, EPD_TIMEOUT_RESET_HIGH);
            }
            command(0x12, NULL, 0);
            phase = SOFT_RESET; deadline = now + BUSY_LIMIT_MS;
            break;
        case SOFT_RESET:
            if (board_epd_busy()) {
                if (now >= deadline) return abort_refresh(now, EPD_TIMEOUT_SOFT_RESET);
                break;
            }
            command(0x01, (const uint8_t[]){199,0,0}, 3);
            command(0x11, (const uint8_t[]){1}, 1);
            command(0x44, (const uint8_t[]){0,24}, 2);
            command(0x45, (const uint8_t[]){199,0,0,0}, 4);
            command(0x3C, (const uint8_t[]){0x05}, 1);
            command(0x18, (const uint8_t[]){0x80}, 1); /* 内部温度传感器 */
            update(0xB1);
            phase = LOAD_OTP; deadline = now + BUSY_LIMIT_MS;
            break;
        case LOAD_OTP:
            if (board_epd_busy()) {
                if (now >= deadline) return abort_refresh(now, EPD_TIMEOUT_LOAD_OTP);
                break;
            }
            info.setup_ms = (unsigned)(now - started);
            stage_started = now;
            plane = 0; select_plane(); phase = WRITE_PLANE;
            break;
        case WRITE_PLANE: {
            uint8_t white[BURST];
            /* 全幅差分和热帧直接给 0x24 写新图、0x26 写旧图。
             * 冷启动小窗口仍恢复双底图，再覆盖 0x24 的变化窗口。 */
            bool old = info.partial && (plane == 1 || (!info.warm && !info.fast));
            const uint8_t *source = (old ? shown : frame) + offset;
            if (!info.partial && plane == 1) {
                memset(white, 0xFF, BURST);
                source = white;
            }
            transfer(true, source, BURST);
            offset += BURST;
            if (offset != FRAME_BYTES) break;
            if (plane == 0) { plane = 1; select_plane(); break; }
            info.base_ms = (unsigned)(now - stage_started);
            stage_started = now;
#if BADGE_ENABLE_CLEAN_FAST
            if (info.profile == EPD_CLEAN_FAST) {
                /* 只将第 1 组整组重复从三遍改成一遍。相反极性和间隔成对保留。 */
                uint8_t candidate[153];
                memcpy(candidate, full_reference_lut, sizeof(candidate));
                candidate[CLEAN_RP1] = 0;
                command(0x32, candidate, sizeof(candidate));
                phase = PARTIAL_LUT; deadline = now + BUSY_LIMIT_MS;
                break;
            }
#endif
            if (!info.partial || info.warm) { start_refresh(now); break; }
            if (info.wave == EPD_OTP2) {
                command(0x3C, (const uint8_t[]){0x80}, 1);
                if (info.fast) start_refresh(now);
                else { select_window(); phase = WRITE_WINDOW; }
                break;
            }
            if (info.wave == EPD_PULSE9) {
                /* SSD1681 的第 60 字节是首组 TPA。只缩短这一段，
                 * 保留原厂极性、频率、补偿段、放电和所有电压参数。 */
                uint8_t trial[153];
                memcpy(trial, partial_lut, sizeof(trial));
                trial[60] = PULSE_TPA;
                command(0x32, trial, sizeof(trial));
            } else {
                command(0x32, partial_lut, 153);
            }
            phase = PARTIAL_LUT; deadline = now + BUSY_LIMIT_MS;
            break;
        }
        case PARTIAL_LUT:
            if (board_epd_busy()) {
                if (now >= deadline) return abort_refresh(now, EPD_TIMEOUT_PARTIAL_LUT);
                break;
            }
#if BADGE_ENABLE_CLEAN_FAST
            if (info.profile == EPD_CLEAN_FAST) {
                write_lut_tail(full_reference_lut);
                command(0x3C, (const uint8_t[]){0x01}, 1);
                start_refresh(now);
                break;
            }
#endif
            write_lut_tail(partial_lut);
            command(0x37, (const uint8_t[10]){[5] = 0x40}, 10);
            command(0x3C, (const uint8_t[]){0x80}, 1);
            /* SSD1681 0xCF 自带上电、模式 2 和掉电。全幅已备好，无须先单独上电。
             * 短脉冲继续走 C0 / 0C / 83，等待升压和放电 BUSY。 */
            if (info.fast && info.wave == EPD_STANDARD) {
                start_refresh(now);
                break;
            }
            update(0xC0);
            phase = PARTIAL_POWER; deadline = now + BUSY_LIMIT_MS;
            break;
        case PARTIAL_POWER:
            if (board_epd_busy()) {
                if (now >= deadline) return abort_refresh(now, EPD_TIMEOUT_PARTIAL_POWER);
                break;
            }
            if (info.fast) start_refresh(now);
            else { select_window(); phase = WRITE_WINDOW; }
            break;
        case WRITE_WINDOW: {
            uint8_t block[BURST];
            rect_t r = regions[region];
            unsigned width = r.right - r.left + 1, size = rect_bytes(r);
            unsigned origin = (SIDE - 1 - r.bottom) * STRIDE + r.left;
            unsigned n = 0;
            while (n < BURST && offset < size) {
                block[n++] = frame[origin + (offset / width) * STRIDE + offset % width];
                ++offset;
            }
            transfer(true, block, n);
            if (offset == size) {
                if (++region < info.windows) select_window();
                else start_refresh(now);
            }
            break;
        }
        case REFRESH:
            busy = board_epd_busy();
            if (busy) saw_busy = true;
            if (!busy && saw_busy) {
                info.busy_ms = (unsigned)(now - stage_started);
                info.ready_ms = (unsigned)(now - started);
                if (!armed && ui_in_flight && info.partial && !info.fast &&
                    info.wave == EPD_STANDARD && partial_count + 1 < PARTIAL_LIMIT &&
                    stats.area + info.pixels < SIDE * SIDE && next_interaction(now)) {
                    /* 自动连刷只用原参考表，绝不继承上次试验选择。 */
                    requested_wave = EPD_STANDARD;
                    automatic = armed = true;
                    info.profile = EPD_TURBO;
                }
                if ((armed && info.partial) || info.wave != EPD_STANDARD) {
                    phase = WARM;
                    deadline = now + (info.wave == EPD_STANDARD ? IDLE_MS : TRIAL_IDLE_MS);
                    next_refresh = now;
                    return complete(now);
                }
                sleep_panel(now, SLEEP_WAIT);
            } else if (now >= deadline) {
                return abort_refresh(now, saw_busy ? EPD_TIMEOUT_REFRESH_RELEASE : EPD_TIMEOUT_REFRESH_ASSERT);
            }
            break;
        case WARM:
            /* 同一次供电、同一局刷 LUT。只允许短时间内连续更新，重复请求不延长窗口。 */
            if (automatic && (!pending || !interactive_page || !ui_page ||
                              now > rapid_until || fast_requested)) armed = false;
            if (armed && now < deadline && !clean_due() && !diagnostic && !full_only) {
                if (prepare(now)) {
                    started = stage_started = now;
                    command(0x44, (const uint8_t[]){0,24}, 2);
                    command(0x45, (const uint8_t[]){199,0,0,0}, 4);
                    plane = 0; select_plane(); phase = WRITE_PLANE;
                    break;
                }
                if (armed) break;
            }
            armed = false;
            /* prepare() 发现大面积更新时可覆盖 info，关电依据本轮选定的模式。 */
            if (requested_wave != EPD_STANDARD) {
                /* 这两种触发序列保留模拟电源。先执行微雪的关电序列，再进入深睡。 */
                update(0x83);
                phase = DISCHARGE;
                deadline = now + DISCHARGE_MS;
                if (!pending) queued_at = now;
                force_full = pending = true;
                break;
            }
            sleep_panel(now, DRAIN);
            break;
        case DISCHARGE:
            if (board_epd_busy()) {
                if (now >= deadline) return abort_refresh(now, EPD_TIMEOUT_DISCHARGE);
                break;
            }
            sleep_panel(now, DRAIN);
            break;
        case DRAIN:
            if (now < deadline) break;
            power_off();
            next_refresh = burst_after = now + BURST_REST_MS;
            return EPD_IDLE;
        case SLEEP_WAIT:
            if (now < deadline) break;
            power_off();
            next_refresh = now + PARTIAL_INTERVAL_MS;
            burst_after = now + BURST_REST_MS;
            return complete(now);
    }
    return EPD_RUNNING;
}

enum epd_result epd_tick(uint64_t now)
{
    spi_error = false;
    enum epd_result result = advance(now);
    /* 一个命令可能包含多段数据。首次失败后停止发送，禁止把半帧记作底图。 */
    return spi_error ? abort_refresh(now, EPD_SPI_ERROR) : result;
}

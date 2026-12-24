/**
 * @file
 * @brief 将 SDK 回调转换为独立的事件副本。
 * @ingroup wireless
 */
#include "radio_sdk.h"
#include "presence.h"
#include "sle_device_manager.h"
#include "sle_device_discovery.h"
#include "sle_connection_manager.h"
#include "sle_ssap_client.h"
#include "sle_ssap_server.h"
#include "sle_errcode.h"
#include "soc_osal.h"
#include "mac_addr.h"
#include <string.h>

enum { ADV_HANDLE = 1, CLASSROOM_MTU = 256 };
static bool sdk_ok(errcode_t result, const char *operation)
{
    if (result) osal_printk("[sle] %s failed: %x\r\n", operation, (unsigned)result);
    return result == 0;
}
/**
 * @brief 检查 SDK 调用结果并在失败时打印操作名。
 * @param call 仅执行一次的 SDK 表达式。
 */
#define SDK_OK(call) sdk_ok((call), #call)

/* 同一个私有 128 位命名空间内分配应用、服务、属性 UUID。 */
static sle_uuid_t uuid(uint8_t endpoint)
{
    sle_uuid_t u = {.len = sizeof(badge_service_id)};
    memcpy(u.uuid, badge_service_id, sizeof(badge_service_id));
    u.uuid[15] = endpoint;
    return u;
}

static uint8_t client, server;
static uint16_t service_handle, property_handle;
badge_address_t radio_address;
static sle_addr_t local_addr;

static badge_address_t address(const sle_addr_t *a)
{
    badge_address_t copy = {.type = a->type};
    memcpy(copy.addr, a->addr, sizeof(copy.addr));
    return copy;
}

static sle_addr_t sdk_address(const badge_address_t *a)
{
    sle_addr_t copy = {.type = a->type};
    memcpy(copy.addr, a->addr, sizeof(copy.addr));
    return copy;
}

static void signal_event(enum radio_event_kind kind, errcode_t status, uint16_t conn, uint16_t arg)
{
    radio_event_t e = {.kind = kind, .status = status, .conn = conn, .argument = arg};
    radio_enqueue(&e);
}

static void enabled(uint8_t status) { signal_event(R_ENABLED, status, 0, 0); }
static void started(uint8_t id, uint16_t handle, errcode_t status)
{
    if (id == server && handle == service_handle) signal_event(R_SERVICE, status, 0, 0);
}
static void advertised(uint32_t id, errcode_t status)
{
    osal_printk("[sle] advertise on id=%u status=%x\r\n", (unsigned)id, (unsigned)status);
    if (id == ADV_HANDLE) signal_event(R_ADVERT, status, 0, 0);
}
static void advert_off(uint32_t id, errcode_t status)
{
    osal_printk("[sle] advertise off id=%u status=%x\r\n", (unsigned)id, (unsigned)status);
    if (id == ADV_HANDLE) signal_event(R_ADVERT_OFF, status, 0, 0);
}
static void terminated(uint32_t id)
{
    osal_printk("[sle] advertise terminated id=%u\r\n", (unsigned)id);
    if (id == ADV_HANDLE) signal_event(R_ADVERT_OFF, 0, 0, 0);
}
static void scan_on(errcode_t status) { signal_event(R_SCAN_ON, status, 0, 0); }
static void scan_off(errcode_t status) { signal_event(R_SCAN_OFF, status, 0, 0); }

/** 扫描诊断仅统计数量，不保留邻居的原始载荷和地址。 */
typedef struct {
    unsigned total, incomplete, other, card, presence, same, last_len, last_status;
} scan_stats_t;
static scan_stats_t stats;

void radio_sdk_scan_report(void)
{
    unsigned long flags = osal_irq_lock();
    scan_stats_t s = stats;
    osal_irq_restore(flags);
    osal_printk("[seek] total=%u incomplete=%u other=%u card=%u valid=%u same=%u len=%u status=%u\r\n",
                s.total, s.incomplete, s.other, s.card, s.presence, s.same, s.last_len, s.last_status);
}

static void found(sle_seek_result_info_t *r)
{
    if (!r) return;
    bool complete = r->data && !r->data_status;
    uint8_t state = 0;
    bool valid = complete && presence_decode(r->data, r->data_length, &state);
    bool card = complete && !valid && card_ad_matches(r->data, r->data_length);
    bool same = valid && r->addr.type == local_addr.type &&
                !memcmp(r->addr.addr, local_addr.addr, sizeof(local_addr.addr));
    unsigned long flags = osal_irq_lock();
    ++stats.total;
    if (!complete) ++stats.incomplete;
    else if (valid) { ++stats.presence; if (same) ++stats.same; }
    else if (card) ++stats.card;
    else ++stats.other;
    stats.last_len = r->data_length;
    stats.last_status = r->data_status;
    osal_irq_restore(flags);
    if (!valid && !card) return;
    radio_event_t e = {.kind = R_FOUND, .addr = address(&r->addr)};
    if (valid) {
        e.kind = R_PRESENCE;
        e.argument = state;
    }
    radio_enqueue(&e);
}

static void connected(uint16_t conn, const sle_addr_t *peer, sle_acb_state_t state,
                      sle_pair_state_t pair, sle_disc_reason_t reason)
{
    if (!peer || (state != SLE_ACB_STATE_CONNECTED && state != SLE_ACB_STATE_DISCONNECTED)) return;
    radio_event_t e = {.kind = state == SLE_ACB_STATE_CONNECTED ? R_CONNECTED : R_LOST,
                       .conn = conn, .addr = address(peer), .argument = pair == SLE_PAIR_PAIRED ? BADGE_PAIRED :
                           pair == SLE_PAIR_PAIRING ? BADGE_PAIRING : BADGE_UNPAIRED, .status = (errcode_t)reason};
    radio_enqueue(&e);
}

static void paired(uint16_t conn, const sle_addr_t *peer, errcode_t status)
{
    if (!peer) return;
    radio_event_t e = {.kind = R_PAIRED, .conn = conn, .addr = address(peer), .status = status};
    radio_enqueue(&e);
}

static void mtu(uint8_t id, uint16_t conn, ssap_exchange_info_t *info, errcode_t status)
{
    if (radio_client_matches(client, id)) signal_event(R_MTU, status, conn, info ? info->mtu_size : 0);
}

static void service_range(uint8_t id, uint16_t conn, ssapc_find_service_result_t *s, errcode_t status)
{
    sle_uuid_t expected = uuid(2);
    if (!radio_client_matches(client, id) || status || !s || s->uuid.len != expected.len ||
        memcmp(s->uuid.uuid, expected.uuid, expected.len)) return;
    radio_event_t e = {.kind = R_SERVICE_RANGE, .conn = conn, .handle = s->start_hdl, .argument = s->end_hdl};
    radio_enqueue(&e);
}

static void property(uint8_t id, uint16_t conn, ssapc_find_property_result_t *result, errcode_t status)
{
    sle_uuid_t expected = uuid(3);
    unsigned rw = SSAP_OPERATE_INDICATION_BIT_READ | SSAP_OPERATE_INDICATION_BIT_WRITE;
    if (radio_client_matches(client, id) && !status && result && result->uuid.len == expected.len &&
        !memcmp(result->uuid.uuid, expected.uuid, expected.len) && (result->operate_indication & rw) == rw)
        signal_event(R_PROPERTY, 0, conn, result->handle);
}

static void discovered(uint8_t id, uint16_t conn, ssapc_find_structure_result_t *result, errcode_t status)
{
    if (!radio_client_matches(client, id)) return;
    if (result && result->type == SSAP_FIND_TYPE_PRIMARY_SERVICE)
        signal_event(R_SERVICES_DONE, status, conn, 0);
    else if (status || (result && result->type == SSAP_FIND_TYPE_PROPERTY))
        signal_event(R_DISCOVERED, status, conn, 0);
}

static void copy_frame(radio_event_t *e, const uint8_t *data, uint16_t n)
{
    if (data && n <= sizeof(e->frame.bytes)) {
        memcpy(e->frame.bytes, data, n);
        e->frame.size = n;
    }
}

static void read_done(uint8_t id, uint16_t conn, ssapc_handle_value_t *result, errcode_t status)
{
    if (!radio_client_matches(client, id)) return;
    radio_event_t e = {.kind = R_READ, .conn = conn, .status = status};
    if (result) {
        e.handle = result->handle;
        /* 本版 WS53 的单属性读确认可能只填数据与长度。没有句柄时 type 也不可靠。 */
        if ((id == 0 && !result->handle) || (result->handle && result->type == SSAP_PROPERTY_TYPE_VALUE))
            copy_frame(&e, result->data, result->data_len);
    }
    radio_enqueue(&e);
}

static void write_done(uint8_t id, uint16_t conn, ssapc_write_result_t *result, errcode_t status)
{
    if (!radio_client_matches(client, id)) return;
    radio_event_t e = {.kind = R_WRITTEN, .conn = conn, .status = status,
                       .handle = result ? result->handle : 0};
    radio_enqueue(&e);
}

static void server_read(uint8_t id, uint16_t conn, ssaps_req_read_cb_t *r, errcode_t status)
{
    if (id != server || !r || !r->need_rsp) return;
    radio_event_t e = {.kind = R_SERVER_READ, .conn = conn, .argument = r->request_id,
                       .handle = r->handle, .status = status};
    if (r->type != SSAP_PROPERTY_TYPE_VALUE || r->handle != property_handle) e.status = ERRCODE_SSAP_INVALID_HANDLE;
    radio_enqueue(&e);
}

static void server_write(uint8_t id, uint16_t conn, ssaps_req_write_cb_t *r, errcode_t status)
{
    if (id != server || !r || !r->need_rsp) return;
    radio_event_t e = {.kind = R_SERVER_WRITE, .conn = conn, .argument = r->request_id,
                       .handle = r->handle, .status = status};
    if (r->type != SSAP_PROPERTY_TYPE_VALUE || r->handle != property_handle) e.status = ERRCODE_SSAP_INVALID_HANDLE;
    copy_frame(&e, r->value, r->length);
    radio_enqueue(&e);
}

bool radio_sdk_enable(void)
{
    static sle_dev_manager_callbacks_t callbacks = {.sle_enable_cb = enabled};
    return SDK_OK(sle_dev_manager_register_callbacks(&callbacks)) && SDK_OK(enable_sle());
}

/** @brief PH3 多块实板曾返回相同的初始公开地址，不能据此判断自己和对端。 */
static bool needs_sle_address(const sle_addr_t *a)
{
    static const uint8_t unset[SLE_ADDR_LEN] = {0}, erased[SLE_ADDR_LEN] = {255,255,255,255,255,255};
    static const uint8_t shared[SLE_ADDR_LEN] = {0xee, 0xef, 0x33, 0x9b, 0x8d, 0x5c};
    return !memcmp(a->addr, unset, sizeof(unset)) || !memcmp(a->addr, erased, sizeof(erased)) ||
           (a->type == SLE_ADDRESS_TYPE_PUBLIC && !memcmp(a->addr, shared, sizeof(shared)));
}

/** @brief 在注册广播和扫描前对齐协议栈地址与 WS53 启动时读取的专用 SLE 地址。 */
static bool init_sle_address(void)
{
    if (!SDK_OK(sle_get_local_addr(&local_addr))) return false;
    if (needs_sle_address(&local_addr)) {
        sle_addr_t configured = {.type = SLE_ADDRESS_TYPE_PUBLIC};
        if (!SDK_OK(get_dev_addr(configured.addr, SLE_ADDR_LEN, IFTYPE_SLE)) || needs_sle_address(&configured)) {
            osal_printk("[sle] missing or shared SLE address; check module provisioning\r\n");
            return false;
        }
        if (!SDK_OK(sle_set_local_addr(&configured)) || !SDK_OK(sle_get_local_addr(&local_addr)) ||
            local_addr.type != configured.type || memcmp(local_addr.addr, configured.addr, SLE_ADDR_LEN)) {
            osal_printk("[sle] SLE address not applied\r\n");
            return false;
        }
        osal_printk("[sle] applied module SLE address\r\n");
    }
    radio_address = address(&local_addr);
    return true;
}

bool radio_sdk_service(void)
{
    static sle_announce_seek_callbacks_t discovery = {.announce_enable_cb = advertised, .announce_disable_cb = advert_off,
        .announce_terminal_cb = terminated, .seek_enable_cb = scan_on, .seek_disable_cb = scan_off, .seek_result_cb = found};
    static sle_connection_callbacks_t link = {.connect_state_changed_cb = connected, .pair_complete_cb = paired};
    static ssapc_callbacks_t c = {.exchange_info_cb = mtu, .find_structure_cb = service_range,
        .ssapc_find_property_cbk = property,
        .find_structure_cmp_cb = discovered, .read_cfm_cb = read_done, .write_cfm_cb = write_done};
    static ssaps_callbacks_t s = {.start_service_cb = started, .read_request_cb = server_read,
                                  .write_request_cb = server_write};
    sle_uuid_t app = uuid(1), service = uuid(2);
    static uint8_t empty[CARD_FRAME];
    ssaps_property_info_t p = {.permissions = SSAP_PERMISSION_READ | SSAP_PERMISSION_WRITE |
        SSAP_PERMISSION_AUTHORIZATION_NEED, .operate_indication = SSAP_OPERATE_INDICATION_BIT_READ |
        SSAP_OPERATE_INDICATION_BIT_WRITE, .value = empty, .value_len = sizeof(empty), .uuid = uuid(3)};
    ssap_exchange_info_t info = {.mtu_size = CLASSROOM_MTU, .version = 1};
    if (!init_sle_address()) return false;
    osal_printk("[sle] local address type=%u\r\n", (unsigned)local_addr.type);
    return SDK_OK(sle_announce_seek_register_callbacks(&discovery)) && SDK_OK(sle_connection_register_callbacks(&link)) &&
           SDK_OK(ssapc_register_callbacks(&c)) && SDK_OK(ssaps_register_callbacks(&s)) &&
           SDK_OK(ssapc_register_client(&app, &client)) && SDK_OK(ssaps_register_server(&app, &server)) &&
           SDK_OK(ssaps_set_info(server, &info)) && SDK_OK(ssaps_add_service_sync(server, &service, 1, &service_handle)) &&
           SDK_OK(ssaps_add_property_sync(server, service_handle, &p, &property_handle)) &&
           SDK_OK(ssaps_start_service(server, service_handle));
}

/* 使用 SDK 默认射频功率。句柄 1 对应锁定版 sle_uart_server 示例。 */
static bool announce(uint8_t mode, uint32_t interval, uint8_t *payload, uint16_t size)
{
    sle_announce_param_t p = {.announce_handle = ADV_HANDLE, .announce_mode = mode,
        .announce_gt_role = SLE_ANNOUNCE_ROLE_T_CAN_NEGO, .announce_level = SLE_ANNOUNCE_LEVEL_NORMAL,
        .announce_channel_map = 7, .announce_tx_power = 0x7f,
        .announce_interval_min = interval, .announce_interval_max = interval,
        .conn_interval_min = 100, .conn_interval_max = 100, .conn_supervision_timeout = 500,
        .own_addr = local_addr};
    /* 本版 WS53 即使使用不可查询广播也需提供响应缓冲。两处共用同一公开数据，
     * 不开放额外字段。省略后实板记录 event:0 status:f，且无使能应答。 */
    sle_announce_data_t data = {.announce_data = payload, .announce_data_len = size,
        .seek_rsp_data = payload, .seek_rsp_data_len = size};
    return SDK_OK(sle_set_announce_param(ADV_HANDLE, &p)) && SDK_OK(sle_set_announce_data(ADV_HANDLE, &data)) &&
           SDK_OK(sle_start_announce(ADV_HANDLE));
}

bool radio_sdk_advertise(void)
{
    static uint8_t payload[CARD_AD_SIZE];
    card_ad_encode(payload);
    return announce(SLE_ANNOUNCE_MODE_CONNECTABLE_SCANABLE, 200, payload, sizeof(payload));
}

bool radio_sdk_share(uint8_t state)
{
    static uint8_t payload[PRESENCE_SIZE];
    return presence_encode(payload, state) &&
           announce(SLE_ANNOUNCE_MODE_NONCONN_NONSCAN, 1600, payload, sizeof(payload));
}

bool radio_sdk_scan(bool nearby)
{
    uint16_t interval = nearby ? 400 : 100;
    sle_seek_param_t p = {.own_addr_type = local_addr.type, .filter_duplicates = !nearby,
        .seek_filter_policy = SLE_SEEK_FILTER_ALLOW_ALL, .seek_phys = SLE_SEEK_PHY_1M,
        .seek_interval = {interval}, .seek_window = {interval}, .seek_type = {SLE_SEEK_PASSIVE}};
    return SDK_OK(sle_set_seek_param(&p)) && SDK_OK(sle_start_seek());
}

bool radio_sdk_discover(uint16_t conn)
{
    ssapc_find_structure_param_t find = {.type = SSAP_FIND_TYPE_PRIMARY_SERVICE, .uuid = uuid(2),
                                          .start_hdl = 1, .end_hdl = 0xffff};
    return !ssapc_find_structure(client, conn, &find);
}

bool radio_sdk_find_property(uint16_t conn, uint16_t start, uint16_t end)
{
    ssapc_find_structure_param_t find = {.type = SSAP_FIND_TYPE_PROPERTY, .start_hdl = start, .end_hdl = end};
    return !ssapc_find_structure(client, conn, &find);
}
bool radio_sdk_mtu(uint16_t conn)
{
    ssap_exchange_info_t info = {.mtu_size = CLASSROOM_MTU, .version = 1};
    return SDK_OK(ssapc_exchange_info_req(client, conn, &info));
}
bool radio_sdk_read(uint16_t conn, uint16_t handle)
{
    return !ssapc_read_req(client, conn, handle, SSAP_PROPERTY_TYPE_VALUE);
}
bool radio_sdk_write(uint16_t conn, uint16_t handle, card_frame_t *f)
{
    ssapc_write_param_t p = {.handle = handle, .type = SSAP_PROPERTY_TYPE_VALUE, .data = f->bytes, .data_len = f->size};
    return !ssapc_write_req(client, conn, &p);
}
bool radio_sdk_reply(const radio_event_t *e, bool ok, card_frame_t *f)
{
    ssaps_send_rsp_t r = {.request_id = e->argument, .status = ok ? 0 : (uint8_t)ERRCODE_SSAP_INVALID_PDU};
    if (ok && f) { r.value = f->bytes; r.value_len = f->size; }
    return !ssaps_send_response(server, e->conn, &r);
}

bool radio_sdk_connect(const badge_address_t *a)
{
    sle_addr_t dest = sdk_address(a);
    return !sle_connect_remote_device(&dest);
}
bool radio_sdk_pair(const badge_address_t *a)
{
    sle_addr_t dest = sdk_address(a);
    return !sle_pair_remote_device(&dest);
}
void radio_sdk_disconnect(const badge_address_t *a)
{
    sle_addr_t dest = sdk_address(a);
    (void)sle_disconnect_remote_device(&dest);
}
bool radio_sdk_stop_advertising(void) { return SDK_OK(sle_stop_announce(ADV_HANDLE)); }
bool radio_sdk_stop_scan(void) { return !sle_stop_seek(); }

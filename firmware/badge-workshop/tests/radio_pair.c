/* 两个独立编译的 radio.c 实例。模拟边界只在 SDK 和屏幕，未知回调和错误通过同一入口注入。 */
#include "radio.h"
#include "radio_sdk.h"
#include "epd.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define NODE(prefix) void prefix##_tick(uint64_t); void prefix##_command(enum radio_command, uint64_t); \
    void prefix##_share(unsigned, uint64_t); void prefix##_browse(bool); \
    unsigned prefix##_selected(void); unsigned prefix##_led(uint64_t); const people_t *prefix##_people(void); \
    void prefix##_enqueue(const radio_event_t *);
NODE(a)
NODE(b)
const uint8_t a_pixels[CARD_BYTES] = { [0]=1, [128]=2, [4972]=3, [4999]=4 };
const uint8_t b_pixels[CARD_BYTES] = { [0]=5, [127]=6, [4781]=7, [4999]=8 };
badge_address_t a_address = {.addr = {1,2,3,4,5,1}}, b_address = {.addr = {1,2,3,4,5,2}};
static uint64_t now;
static int node, saves[2], data_writes, invites, discoveries;
static bool advertising[2], connected, bonded, corrupt, no_final_ack, busy_room;
static bool searching[2];
static bool wrong_read_handle, stale_invite;
static uint16_t request;
static enum radio_event_kind awaiting;

static const badge_address_t *addr(int n) { return n ? &b_address : &a_address; }
static void post(int n, radio_event_t e)
{
    e.conn = n ? 9 : 0;
    if (n) b_enqueue(&e); else a_enqueue(&e);
}
static void ticks(unsigned ms)
{
    uint64_t end = now + ms;
    while (now < end) {
        now += 10;
        /* 真实扫描是一个时间窗口，两台设备可能以不同顺序让出分享句柄。 */
        if (now % 100 == 0) {
            for (int i=0; i<2; ++i)
                if (searching[i] && advertising[1-i])
                    post(i,(radio_event_t){.kind=R_FOUND,.addr=*addr(1-i)});
        }
        node=0; a_tick(now);
        node=1; b_tick(now);
    }
}
static void command(int n, enum radio_command op)
{
    node = n;
    if (n) b_command(op, now); else a_command(op, now);
}
void epd_request(enum epd_page page) { assert(page == PAGE_PEER); }
void epd_save_peer(const uint8_t p[CARD_BYTES])
{
    assert(!memcmp(p, node ? a_pixels : b_pixels, CARD_BYTES));
    saves[node]++;
}
bool radio_sdk_enable(void) { post(node,(radio_event_t){.kind=R_ENABLED}); return true; }
bool radio_sdk_service(void) { post(node,(radio_event_t){.kind=R_SERVICE}); return true; }
static bool sharing[2], scanning[2], fail_start, delay_stop;
static uint8_t air[2][PRESENCE_SIZE];
bool radio_sdk_share(uint8_t state)
{
    assert(!advertising[node] && !sharing[node] && !scanning[node] && !connected);
    if (fail_start) return false;
    assert(presence_encode(air[node], state));
    sharing[node] = true;
    post(node, (radio_event_t){.kind=R_ADVERT});
    return true;
}
bool radio_sdk_advertise(void) { assert(!sharing[node] && !scanning[node]); advertising[node]=true; post(node,(radio_event_t){.kind=R_ADVERT}); return true; }
bool radio_sdk_stop_advertising(void)
{
    if (delay_stop) return true;
    advertising[node]=sharing[node]=false;
    post(node,(radio_event_t){.kind=R_ADVERT_OFF}); return true;
}
bool radio_sdk_scan(bool nearby)
{
    assert(!sharing[node] && !advertising[node] && !scanning[node]);
    scanning[node]=true;
    post(node,(radio_event_t){.kind=R_SCAN_ON});
    if (nearby) return true;
    searching[node]=true;
    if (busy_room) post(node,(radio_event_t){.kind=R_FOUND,.addr={.addr={9,9,9,9,9,9}}});
    return true;
}
bool radio_sdk_stop_scan(void) { scanning[node]=searching[node]=false; post(node,(radio_event_t){.kind=R_SCAN_OFF}); return true; }
bool radio_sdk_connect(const badge_address_t *a)
{
    assert(!connected && advertising[1-node] && !memcmp(a,addr(1-node),sizeof(*a)));
    connected = true; advertising[1-node] = false;
    for (int n=0; n<2; ++n) post(n,(radio_event_t){.kind=R_CONNECTED,.addr=*addr(1-n),
                                      .argument=bonded ? BADGE_PAIRED : BADGE_UNPAIRED});
    return true;
}
bool radio_sdk_pair(const badge_address_t *a)
{
    assert(!memcmp(a,addr(1-node),sizeof(*a))); bonded=true;
    for (int n=0; n<2; ++n) post(n,(radio_event_t){.kind=R_PAIRED,.addr=*addr(1-n)});
    return true;
}
void radio_sdk_disconnect(const badge_address_t *a)
{
    (void)a;
    if (!connected) return;
    connected=false;
    for (int n=0; n<2; ++n) post(n,(radio_event_t){.kind=R_LOST,.addr=*addr(1-n)});
}
bool radio_sdk_mtu(uint16_t conn)
{
    /* 别的连接及迟到的失败回调不得打断本次邀请。 */
    radio_event_t other = {.kind=R_MTU,.conn=conn+1,.status=1};
    if (node) b_enqueue(&other); else a_enqueue(&other);
    if (radio_client_matches(1, 0)) post(node,(radio_event_t){.kind=R_MTU,.argument=256});
    post(node,(radio_event_t){.kind=R_MTU,.status=1});
    return true;
}
bool radio_sdk_discover(uint16_t conn)
{
    (void)conn;
    ++discoveries;
    post(node,(radio_event_t){.kind=R_SERVICE_RANGE,.handle=70,.argument=75});
    post(node,(radio_event_t){.kind=R_SERVICES_DONE});
    return true;
}
bool radio_sdk_find_property(uint16_t conn, uint16_t start, uint16_t end)
{
    (void)conn; assert(start==70 && end==75);
    post(node,(radio_event_t){.kind=R_PROPERTY,.argument=72});
    post(node,(radio_event_t){.kind=R_DISCOVERED}); return true;
}
bool radio_sdk_read(uint16_t conn, uint16_t handle)
{
    assert(connected && handle==72 && conn==(node ? 9 : 0));
    awaiting=R_READ;
    post(1-node,(radio_event_t){.kind=R_SERVER_READ,.handle=handle,.argument=++request});
    return true;
}
bool radio_sdk_write(uint16_t conn, uint16_t handle, card_frame_t *f)
{
    assert(connected && handle==72 && conn==(node ? 9 : 0));
    awaiting=R_WRITTEN;
    radio_event_t e={.kind=R_SERVER_WRITE,.handle=handle,.argument=++request,.frame=*f};
    if (f->bytes[1]==CARD_INVITE) invites++;
    if (f->bytes[1]==CARD_DATA) {
        data_writes++;
        if (corrupt) e.frame.bytes[CARD_HEADER] ^= 1;
    }
    post(1-node,e);
    return true;
}
bool radio_sdk_reply(const radio_event_t *e, bool ok, card_frame_t *f)
{
    assert(e->argument==request);
    if (!connected) return false;
    if (no_final_ack && e->kind==R_SERVER_WRITE && e->frame.bytes[1]==CARD_COMMIT) return true;
    radio_event_t result={.kind=awaiting,.handle=e->handle,.status=ok ? 0 : 1};
    if (f && ok) {
        result.frame=*f;
        /* 发起方 A 模拟 WS53 缺省句柄，B 保留显式句柄。 */
        if (node == 1) result.handle=0;
        if (wrong_read_handle) result.handle=73;
        if (stale_invite) result.frame.bytes[2] ^= 1;
    }
    post(1-node,result);
    return true;
}

static void invite(int initiator)
{
    int previous=invites;
    command(1-initiator,RADIO_RIGHT);
    command(initiator,RADIO_A);
    ticks(2600);
    if (busy_room) {
        assert(invites==previous && !connected);
        command(initiator,RADIO_RIGHT);
        command(initiator,RADIO_A);
        ticks(300);
    }
    assert(connected && invites==previous+1);
}
static void done(int a, int b)
{
    ticks(3200);
    assert(!connected && saves[0]==a && saves[1]==b);
}
static void check_invalid_frames(void)
{
    static card_transfer_t client, server;
    card_frame_t msg, reply, next;
    transfer_invite(&client, 7, &msg);
    assert(transfer_server_write(&server, b_pixels, &msg));
    assert(!transfer_commit_ack(&client));
    assert(transfer_server_read(&server, b_pixels, &reply) && reply.size == CARD_HEADER);
    assert(transfer_client_read(&client, a_pixels, &reply, &next) && !next.size);
    assert(transfer_decide(&server, true));
    assert(transfer_server_read(&server, b_pixels, &reply));
    assert(transfer_client_read(&client, a_pixels, &reply, &next));
    msg = next;
    msg.bytes[2] = 6; assert(!transfer_server_write(&server, b_pixels, &msg));
    msg = next;
    msg.size--; assert(!transfer_server_write(&server, b_pixels, &msg));
    msg = next;
    msg.bytes[6] = 128; assert(!transfer_server_write(&server, b_pixels, &msg));
    assert(server.offset == 0 && transfer_server_write(&server, b_pixels, &next));
    assert(!transfer_server_write(&server, b_pixels, &next));
    transfer_reset(&server);
    assert(!transfer_server_write(&server, b_pixels, &next) && !transfer_decide(&server, true));
}

static void check_wire(void)
{
    const uint8_t expected[] = {1,1,1,2,1,2,4,18,0x83,0x5b,0x8d,4,0xaf,0x52,0x4b,0x1a,
                                0xa9,0xdc,0x68,0x69,0x62,0x61,0x64,2,1,2};
    uint8_t data[27], result = 99;
    assert(!presence_encode(data, PRESENCE_OFF) && !presence_encode(NULL, 0));
    assert(!presence_decode(NULL, 26, &result) && !presence_decode(data, 26, NULL));
    assert(presence_encode(data, 2) && !memcmp(data, expected, sizeof(expected)));
    for (unsigned n = 0; n <= 27; ++n)
        if (n != 26) assert(!presence_decode(data, n, &result) && result == 99);
    for (unsigned i = 0; i < 26; ++i) {
        data[i] ^= 0x80;
        assert(!presence_decode(data, 26, &result) && result == 99);
        data[i] ^= 0x80;
    }
    for (unsigned i = 0; i < 256; ++i) {
        data[25] = i;
        assert(presence_decode(data, 26, &result) == (i < 4));
        if (i < 4) assert(result == i);
    }
    assert(!card_ad_matches(expected,sizeof(expected)));
    card_ad_encode(data);
    assert(card_ad_matches(data,CARD_AD_SIZE) && !presence_decode(data,CARD_AD_SIZE,&result));
    assert(!card_ad_matches(data,CARD_AD_SIZE-1) && !card_ad_matches(NULL,CARD_AD_SIZE));
    data[8] ^= 1;
    assert(!card_ad_matches(data,CARD_AD_SIZE));
    assert(card_ad_matches((const uint8_t *)"\x02\x01\x01\x02\x02\x00\x0f\x0b" "HiSpark-Card/1",22));
    puts("PASS  SLE TLV、名片隔离与旧版兼容、四态、坏长度、错误 UUID、版本和越界状态");
}

static void receive(void)
{
    uint8_t state;
    assert(sharing[0] && scanning[1] && presence_decode(air[0], PRESENCE_SIZE, &state));
    post(1,(radio_event_t){.kind=R_PRESENCE,.argument=state,.addr=a_address});
    ticks(20);
}

static void check_nearby(void)
{
    assert(a_selected()==PRESENCE_OFF && !sharing[0] && !sharing[1]);
    fail_start=true; a_share(1, now); ticks(50);
    assert(a_people()->unavailable && !sharing[0]);
    fail_start=false; b_browse(true); ticks(3100);
    assert(!a_people()->unavailable && !b_people()->count);
    /* 复现实板同址。只改扫描端为独立地址，同一旧版广播即可正常入表。 */
    badge_address_t original_a = a_address, original_b = b_address;
    a_address = b_address = (badge_address_t){.addr={0xee,0xef,0x33,0x9b,0x8d,0x5c}};
    assert(b_people()->self == 0xe1c9e8e1u);
    receive();
    assert(!b_people()->count);
    b_address = original_b;
    receive();
    assert(b_people()->count == 1 && b_people()->people[0].id == 0xe1c9e8e1u);
    assert(b_people()->people[0].id != b_people()->self);
    b_browse(false); b_browse(true);
    a_address = original_a;
    puts("PASS  同址过滤、仅升级扫描端后识别原广播");
    receive();
    unsigned rev = b_people()->revision;
    receive();
    assert(b_people()->count==1 && b_people()->revision==rev && b_people()->people[0].state==1);
    a_share(2, now); ticks(100); receive();
    assert(b_people()->count==1 && b_people()->people[0].state==2);
    post(1,(radio_event_t){.kind=R_PRESENCE,.addr=b_address});
    post(1,(radio_event_t){.kind=R_PRESENCE,.addr=a_address,.argument=5});
    ticks(20); assert(b_people()->count==1 && b_people()->people[0].state==2);
    for (unsigned i=0; i<PEOPLE_MAX; ++i) {
        post(1,(radio_event_t){.kind=R_PRESENCE,.addr={.addr={3,4,5,6,7,i}}});
        ticks(10);
    }
    assert(b_people()->count==PEOPLE_MAX && b_people()->full);
    a_share(PRESENCE_OFF, now); ticks(12010);
    assert(!sharing[0] && b_people()->count==0 && !b_people()->full);
    b_share(0,now); ticks(100);
    bool sent=false, sought=false;
    for (unsigned i=0; i<50; ++i) { ticks(100); sent |= sharing[1]; sought |= scanning[1]; }
    assert(sent && sought);
    b_browse(false); a_share(3, now); ticks(200);
    assert(sharing[0] && sharing[1] && !scanning[1]);
    /* 两端同时打开附近页，只有广播与对端扫描窗口相遇才投递。 */
    a_browse(true); b_browse(true);
    for (unsigned i=0; i<60; ++i) {
        ticks(200);
        for (int n=0; n<2; ++n) {
            if (!sharing[n] || !scanning[1-n]) continue;
            uint8_t state;
            assert(presence_decode(air[n],sizeof(air[n]),&state));
            post(1-n,(radio_event_t){.kind=R_PRESENCE,.addr=*addr(n),.argument=state});
        }
    }
    ticks(20);
    assert(a_people()->count==1 && a_people()->people[0].state==0);
    assert(b_people()->count==1 && b_people()->people[0].state==3);
    assert(a_people()->self == b_people()->people[0].id && b_people()->self == a_people()->people[0].id);
    for (unsigned i=0; i<100; ++i)
        post(1,(radio_event_t){.kind=R_PRESENCE,.addr=a_address,.argument=3});
    a_browse(false); b_browse(false); ticks(200);
    assert(!a_people()->count && !b_people()->count && sharing[0] && sharing[1]);
    puts("PASS  双实例同时浏览、编号一致性、扫描事件突发与退出恢复");
    command(0,RADIO_A); ticks(2400);
    assert(sharing[0] && !connected && !invites);
    delay_stop=true;
    command(0,RADIO_A); ticks(100); assert(!scanning[0]);
    command(0,RADIO_B); delay_stop=false; ticks(2200);
    assert(sharing[0] && !scanning[0]);
    puts("PASS  分享回调、扫描轮换、去重、更新、自身、容量、过期、停止、延迟停发与取消");
}

int main(void)
{
    assert(radio_client_matches(1, 1) && radio_client_matches(1, 0));
    assert(!radio_client_matches(1, 2) && !radio_client_matches(0, 1));
    check_wire();
    check_invalid_frames();
    ticks(5200);
    check_nearby();
    invite(0);
    assert(discoveries == 1);
    /* 等待接收方确认时，双方按同一邀请号循环四次亮灯，不能提前发图。 */
    unsigned lit = 0, edges = 0;
    for (unsigned i = 0; i < 360; ++i) {
        unsigned color = a_led(now);
        assert(color == b_led(now));
        if (color) {
            ++lit;
            if (!a_led(now - 10)) ++edges;
        }
        ticks(10);
    }
    assert(edges == 4 && lit == 140);
    puts("PASS  邀请待确认时双方颜色一致，每 3.6 秒亮四次");
    assert(data_writes==0 && saves[0]==0 && saves[1]==0);
    command(1,RADIO_B); done(0,0);
    invite(0); wrong_read_handle=true; done(0,0); wrong_read_handle=false;
    invite(0); stale_invite=true; done(0,0); stale_invite=false;
    assert(!data_writes);
    puts("PASS  SSAP 客户端编号 0、缺省读句柄、错句柄与旧邀请号隔离");
    invite(0); command(0,RADIO_B); done(0,0);
    invite(0); ticks(61000); done(0,0);
    busy_room=true; invite(0); command(1,RADIO_A); done(1,1); busy_room=false;
    assert(data_writes==40);
    invite(1); command(0,RADIO_A); ticks(500);
    assert(connected && data_writes>40 && data_writes<80);
    radio_sdk_disconnect(addr(0)); done(1,1);
    corrupt=true; invite(1); command(0,RADIO_A); done(1,1); corrupt=false;
    no_final_ack=true; invite(1); command(0,RADIO_A); done(2,1); no_final_ack=false;
    invite(1); command(0,RADIO_A); done(3,2);
    assert(sharing[0] && sharing[1]);
    ticks(45*60000+100);
    assert(!sharing[0] && !sharing[1] && a_selected()==PRESENCE_OFF);
    /* 停止应答缺失时不允许接着连接。迟到应答只能解锁，不能重放旧邀请。 */
    a_share(0,now); ticks(100);
    delay_stop=true;
    command(0,RADIO_A); ticks(9000);
    assert(a_people()->unavailable && sharing[0] && !scanning[0]);
    a_share(PRESENCE_OFF,now);
    delay_stop=sharing[0]=false;
    post(0,(radio_event_t){.kind=R_ADVERT_OFF}); ticks(100);
    assert(!a_people()->unavailable && !scanning[0]);
    puts("PASS  分享到期、停止应答丢失、超时锁定和迟到回调恢复");
    puts("PASS  two badge firmware actors: consent, selection, decline, cancel, timeout, CRC, disconnect, lost final ACK, retry");
    return 0;
}

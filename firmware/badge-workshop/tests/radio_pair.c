/* 两个独立编译的 radio.c 实例。模拟边界只在 SDK 和屏幕，未知回调和错误通过同一入口注入。 */
#include "radio.h"
#include "radio_sdk.h"
#include "epd.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define NODE(prefix) void prefix##_tick(uint64_t); void prefix##_command(enum radio_command, uint64_t); \
    void prefix##_enqueue(const radio_event_t *);
NODE(a)
NODE(b)
const uint8_t a_pixels[CARD_BYTES] = { [0]=1, [128]=2, [4972]=3, [4999]=4 };
const uint8_t b_pixels[CARD_BYTES] = { [0]=5, [127]=6, [4781]=7, [4999]=8 };
badge_address_t a_address = {.addr = {1,2,3,4,5,1}}, b_address = {.addr = {1,2,3,4,5,2}};
static uint64_t now;
static int node, saves[2], data_writes, invites;
static bool advertising[2], connected, bonded, corrupt, no_final_ack, busy_room;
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
bool radio_sdk_advertise(void) { advertising[node]=true; post(node,(radio_event_t){.kind=R_ADVERT}); return true; }
void radio_sdk_stop_advertising(void) { advertising[node]=false; post(node,(radio_event_t){.kind=R_ADVERT_OFF}); }
bool radio_sdk_scan(void)
{
    post(node,(radio_event_t){.kind=R_SCAN_ON});
    if (busy_room) post(node,(radio_event_t){.kind=R_FOUND,.addr={.addr={9,9,9,9,9,9}}});
    if (advertising[1-node]) post(node,(radio_event_t){.kind=R_FOUND,.addr=*addr(1-node)});
    return true;
}
bool radio_sdk_stop_scan(void) { post(node,(radio_event_t){.kind=R_SCAN_OFF}); return true; }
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
    (void)conn; post(node,(radio_event_t){.kind=R_MTU,.argument=256}); return true;
}
bool radio_sdk_discover(uint16_t conn)
{
    (void)conn;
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
    if (f && ok) result.frame=*f;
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

int main(void)
{
    check_invalid_frames();
    ticks(5200);
    invite(0); ticks(2000);
    assert(data_writes==0 && saves[0]==0 && saves[1]==0);
    command(1,RADIO_B); done(0,0);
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
    puts("PASS  two badge firmware actors: consent, selection, decline, cancel, timeout, CRC, disconnect, lost final ACK, retry");
    return 0;
}

/** @file 电池续航测量。掉电前最后一次成功写入的时间作为本轮时长下限。 */
#include "runtime.h"
#include "nv.h"
#include "soc_osal.h"

enum {
    RUNTIME_KEY_BASE = 0x5b21, /* WS53 用户普通 NV 区，连续两个键。 */
    SAVE_SECONDS = 300,
    RETRY_SECONDS = 30
};

typedef struct {
    uint32_t magic;
    uint32_t sequence;
    uint32_t elapsed_s;
    uint32_t check;
} runtime_record_t;

static const uint32_t record_magic = 0x42445231U; /* BDR1 */
static bool loaded, have_previous;
static unsigned next_slot;
static uint32_t sequence, previous_s;
static errcode_t storage_status;

static uint32_t uptime_s(void)
{
    /* WS53 在 tickless 唤醒时补偿 LiteOS tick，使用 64 位计数再换算秒。 */
    return (uint32_t)(osal_get_jiffies() / osal_msecs_to_jiffies(1000));
}

static uint32_t record_check(const runtime_record_t *record)
{
    return ~(record->magic ^ record->sequence ^ record->elapsed_s);
}

static errcode_t load_previous(void)
{
    runtime_record_t newest = {0};
    bool found = false;
    for (unsigned slot = 0; slot < 2; ++slot) {
        runtime_record_t record;
        uint16_t length = 0;
        errcode_t status = uapi_nv_read((uint16_t)(RUNTIME_KEY_BASE + slot), sizeof(record),
                                        &length, (uint8_t *)&record);
        if (status == ERRCODE_NV_KEY_NOT_FOUND) continue;
        if (status != ERRCODE_SUCC) return status;
        if (length != sizeof(record) || record.magic != record_magic ||
            record.check != record_check(&record)) continue;
        /* 写入序号可回绕。两个有效槽的序号正常相邻。 */
        if (!found || (uint32_t)(record.sequence - newest.sequence) < 0x80000000U) {
            newest = record;
            next_slot = 1U - slot;
            found = true;
        }
    }
    have_previous = found;
    previous_s = newest.elapsed_s;
    sequence = newest.sequence;
    loaded = true;
    return ERRCODE_SUCC;
}

uint32_t runtime_checkpoint(void)
{
    if (!loaded) {
        storage_status = load_previous();
        if (storage_status != ERRCODE_SUCC) return RETRY_SECONDS * 1000U;
    }

    uint32_t now_s = uptime_s();
    runtime_record_t record = {record_magic, sequence + 1U, now_s, 0};
    record.check = record_check(&record);
    /* WS53 默认同步写 NV。只改较旧的槽，写完才能推进序号。 */
    storage_status = uapi_nv_write((uint16_t)(RUNTIME_KEY_BASE + next_slot),
                                   (const uint8_t *)&record, sizeof(record));
    if (storage_status != ERRCODE_SUCC) return RETRY_SECONDS * 1000U;
    sequence = record.sequence;
    next_slot = 1U - next_slot;
    return (SAVE_SECONDS - now_s % SAVE_SECONDS) * 1000U;
}

void runtime_report(void)
{
    if (have_previous) {
        osal_printk("[runtime] last_min_s=%u\r\n", (unsigned)previous_s);
    } else {
        osal_printk("[runtime] last_min_s=%s\r\n", loaded ? "none" : "unknown");
    }
    osal_printk("[runtime] current_s=%u interval_s=%u nv_status=0x%x\r\n",
                (unsigned)uptime_s(), (unsigned)SAVE_SECONDS, (unsigned)storage_status);
}

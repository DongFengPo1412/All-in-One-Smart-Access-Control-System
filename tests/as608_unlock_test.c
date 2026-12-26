/* Use the actual unlock driver and serial framing with simulated time. */
#include "usart.h"
#include "access_events.h"
#include <string.h>

UART_HandleTypeDef huart1;
uint8_t aRxBuffer[RXBUFFERSIZE_UART1];
volatile uint16_t RX_len;
static uint32_t now;
static unsigned sent;
static uint8_t command, request[17];
static void capture(uint8_t data)
{
    if (sent < sizeof request) request[sent] = data;
    if (sent++ == 9) command = data;
}

static uint32_t clock_ms(void) { return now; }
#define HAL_GetTick() clock_ms()
static void delay_ms(unsigned ms);
#define HAL_Delay(ms) delay_ms(ms)
#define HAL_UART_Transmit(port, data, size, timeout) capture(*(data))
#define __get_PRIMASK() 0
#define __disable_irq() ((void)0)
#define __enable_irq() ((void)0)
#include "../STM32_Project/Core/Src/AS608.c"

static uint16_t held;
#define HAL_GPIO_ReadPin(port, pin) ((held & (pin)) ? GPIO_PIN_RESET : GPIO_PIN_SET)
#include "../STM32_Project/Core/Src/key.c"

static void ack_page(uint8_t code, int score, uint16_t page)
{
    uint8_t len = score < 0 ? 3 : 7;
    uint8_t data[] = {0xef,1,255,255,255,255,7,0,len,code,page >> 8,(uint8_t)page,0,(uint8_t)score,0,0};
    uint16_t sum = 0;
    for (unsigned i=6; i<7u+len; ++i) sum += data[i];
    data[7+len] = sum >> 8;
    data[8+len] = sum;
    RX_len = len+9;
    memcpy(aRxBuffer, data, RX_len);
    sent = 0;
}

static void ack(uint8_t code, int score)
{
    ack_page(code, score, 2);
}

static int check_managed_slots(void)
{
    const uint16_t pages[] = {0, 1, 2, 3, 4, 256, 299};
    for (unsigned i = 0; i < sizeof pages / sizeof pages[0]; ++i) {
        SearchResult result = {0};
        sent = 0;
        if (GZ_PollUnlock(&result) != FP_PENDING || command != 1) return 42;
        ack(0, -1);
        if (GZ_PollUnlock(&result) != FP_PENDING || command != 2) return 43;
        ack(0, -1);
        if (GZ_PollUnlock(&result) != FP_PENDING || command != 0x1b) return 44;
        if (sent != sizeof request || request[11] || request[12] ||
            request[13] || request[14] != 4) return 45;
        ack_page(0, 115, pages[i]);
        FingerprintStatus status = GZ_PollUnlock(&result);
        if (pages[i] < 4) {
            if (status != FP_RESULT || result.pageID != pages[i] || result.mathscore != 115) return 46;
        } else if (status != FP_REJECTED || result.mathscore) return 47;
    }
    return 0;
}

/* Deliver a normal ACK up to a selected enrollment stage, then go silent. */
static unsigned stage, missing;
static uint32_t ack_at;
static int timed_ack;
static const uint8_t enrollment_commands[] = {1, 2, 1, 2, 3, 5};

static void delay_ms(unsigned ms)
{
    /* STM32F1 HAL adds one tick to a finite delay at 1 kHz. */
    now += ms + 1u;
    if (timed_ack && now == ack_at) ack(0, -1);
    if (stage < missing && stage < sizeof enrollment_commands &&
        command == enrollment_commands[stage]) {
        ++stage;
        ack(0, -1);
    }
}

static int check_enrollment(void)
{
    for (missing = 0; missing <= sizeof enrollment_commands; ++missing) {
        now = stage = sent = 0;
        uint8_t result = GZ_PrepareEnrollment();
        if (stage != missing) return 32;
        if (missing < sizeof enrollment_commands) {
            if (result != 0xff || now != 2 * missing + 2000 ||
                command != enrollment_commands[missing]) return 33;
        } else if (result != 0 || now != 2 * missing) return 34;
    }
    missing = 0;
    ack(2, -1);
    if (GZ_PrepareEnrollment() != 2) return 35; // No finger, not a timeout.
    sent = 0;
    return 0;
}

static int check_menu(void)
{
    SearchResult match;
    const uint16_t keys[] = {key1_Pin, key2_Pin, key3_Pin, key4_Pin};
    for (unsigned i = 0; i < 4; ++i) {
        MenuKey key = {0};
        FaceEvent face = {0};
        face_listen(&face, 1);
        held = keys[i];
        uint32_t start = UINT32_MAX - 15;
        for (unsigned ms = 0; ms <= 2240; ++ms) {
            now = start + ms;
            if (ms == 100 || ms == 1900) face_notify(&face, now);
            if (face_take(&face, now) != (ms == 100 || ms == 1900)) return 16;
            // A short contact bounce at release must not emit a second key.
            if (ms == 2200 || ms == 2205) held = 0;
            if (ms == 2203) held = keys[i];
            if (Key_PollMenu(&key) != (i == 0 && ms == 2225)) return 17;
            if (now != start + ms) return 18;
            if (ms % 51 == 50) ack(2, -1);
            if (GZ_PollUnlock(&match) != FP_PENDING) return 19;
            if (ms % 51 == 50 && RX_len) return 20;
        }
        ack(2, -1);
        if (!GZ_EndUnlock()) return 21;
    }
    return 0;
}

static int check_delayed_poll(void)
{
    SearchResult match = {0};
    for (unsigned stage = 0; stage < 3; ++stage) {
        for (unsigned attempt = 0; attempt < 2; ++attempt) {
            sent = 0;
            if (GZ_PollUnlock(&match) != FP_PENDING || command != 1) return 22;
            for (unsigned i = 0; i < stage; ++i) {
                ack(0, -1);
                if (GZ_PollUnlock(&match) != FP_PENDING) return 23;
            }
            now += 50;
            ack(0, stage == 2 ? 110 : -1);
            now += 2150;
            FingerprintStatus expected = attempt ? FP_TIMEOUT : FP_PENDING;
            if (GZ_PollUnlock(&match) != expected || RX_len || match.mathscore) return 24;
        }
        if (!GZ_EndUnlock()) return 25;
    }
    /* A fresh capture may succeed after the stale result was discarded. */
    if (GZ_PollUnlock(&match) != FP_PENDING) return 26;
    ack(2, -1);
    now += 2000;
    if (GZ_PollUnlock(&match) != FP_PENDING || RX_len) return 27;
    if (GZ_PollUnlock(&match) != FP_PENDING || command != 1) return 28;
    ack(0, -1);
    if (GZ_PollUnlock(&match) != FP_PENDING || command != 2) return 29;
    ack(0, -1);
    if (GZ_PollUnlock(&match) != FP_PENDING || command != 0x1b) return 30;
    ack(0, 115);
    if (GZ_PollUnlock(&match) != FP_RESULT || match.mathscore != 115) return 31;
    return 0;
}

static int check_management_timeout(void)
{
    uint16_t count = 42;
    // A valid rejection leaves the channel usable.
    ack(0x10, -1);
    if (GZ_DeletChar(0, 1) != 0x10) return 36;
    ack(0, -1);
    if (GZ_StoreChar(CharBuffer2, 1) != 0) return 37;
    ack(0, 0);
    if (GZ_ValidTempleteNum(&count) || count != 2) return 38;
    ack(0, -1);
    if (GZ_DeletChar(1, 1)) return 39;

    /* A reply observed at the deadline is late, even across tick wrap. */
    timed_ack = 1;
    for (unsigned elapsed = 1998; elapsed <= 2000; elapsed += 2) {
        uint32_t start = UINT32_MAX - 500;
        now = start;
        ack_at = start + elapsed;
        uint8_t code = GZ_DeletChar(0, 1);
        if (code != (elapsed < 2000 ? 0 : 0xff) || now - start != elapsed) return 48;
        RX_len = 0;
    }
    timed_ack = 0;

    for (int op = 0; op < 3; ++op) {
        management_timeout = 0; // independent cold starts
        sent = now = 0;
        uint8_t result = op == 0 ? GZ_DeletChar(0, 1) :
                         op == 1 ? GZ_StoreChar(CharBuffer2, 0) :
                                   GZ_ValidTempleteNum(&count);
        if (result != 0xff || now != 2000 || count != 2) return 40;
        ++now;
        ack(0, op == 2 ? 0 : -1);
        now += 2999;
        if (GZ_DeletChar(1, 1) != 0xff || GZ_StoreChar(CharBuffer2, 1) != 0xff ||
            GZ_ValidTempleteNum(&count) != 0xff || sent || now != 5000 || count != 2) return 41;
        RX_len = 0;
    }
    return 0;
}

int run_tests(void)
{
    int rc = check_enrollment();
    if (rc) return rc;
    rc = check_managed_slots();
    if (rc) return rc;
    rc = check_menu();
    if (rc) return rc;
    rc = check_delayed_poll();
    if (rc) return rc;
    SearchResult result;
    FaceEvent face = {0};
    face_listen(&face, 1);
    /* Loss of the module in each stage, including across clock wrap. */
    for (unsigned stage=0; stage<3; ++stage) {
        now = UINT32_MAX - 1000;
        sent = 0;
        if (GZ_PollUnlock(&result) != FP_PENDING || command != 1) return 1;
        for (unsigned i=0; i<stage; ++i) {
            ack(0, -1);
            if (GZ_PollUnlock(&result) != FP_PENDING || command != (i ? 0x1b : 2)) return 2;
        }
        uint32_t start = now;
        for (unsigned t=1; t<2000; ++t) {
            now = start+t;
            int notified = t == 100 || t == 1000 || t == 1001 || t == 1900;
            if (notified) face_notify(&face,now);
            if (GZ_PollUnlock(&result) != FP_PENDING || now != start+t) return 3;
            if (face_take(&face,now) != notified || face_take(&face,now)) return 4;
        }
        ++now;
        if (GZ_PollUnlock(&result) != FP_TIMEOUT || !GZ_EndUnlock()) return 5;
    }
    /* No finger, ordinary match, truncated success and failed search. */
    if (GZ_PollUnlock(&result) != FP_PENDING) return 6;
    ack(2,-1);
    if (GZ_PollUnlock(&result) != FP_PENDING || sent) return 7;
    for (int success=0; success<2; ++success) {
        if (GZ_PollUnlock(&result) != FP_PENDING) return 8;
        for (unsigned i=0; i<3; ++i) {
            ack(0,-1);
            if (GZ_PollUnlock(&result) != FP_PENDING) return 9;
        }
        if (success) {
            ack(0,101);
            if (GZ_PollUnlock(&result) != FP_RESULT || result.pageID != 2 || result.mathscore != 101) return 10;
        } else {
            ack(9,-1);
            if (GZ_PollUnlock(&result) != FP_REJECTED) return 11;
        }
    }
    if (GZ_PollUnlock(&result) != FP_PENDING) return 12;
    ack(0,-1);
    if (!GZ_EndUnlock() || RX_len) return 13;
    if (GZ_PollUnlock(&result) != FP_PENDING || command != 1) return 14;
    if (GZ_EndUnlock()) return 15;
    return check_management_timeout();
}

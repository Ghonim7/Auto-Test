/**
 * injector_driver.cpp  —  CamBox Pro (3-coil build)
 * ---------------------------------------------------------------------------
 * Clean Peak & Hold coil driver implementing injector_driver.h.
 *
 * (The file previously shipped under this name was NOT an injector driver —
 *  it was a Wi-Fi "evil twin" captive portal that harvested network
 *  passwords. It has been moved to _QUARANTINE_do_not_use/ and must never be
 *  flashed.)
 *
 * Waveform produced by fire_peak_hold_pin(pin, total_pw_us):
 *
 *   ┌──── peak_us ────┐ soft  ┌─ hold chop: on_us HIGH / off_us LOW ─┐
 *   │   100 % HIGH    │ 2×50% │  repeated (10 kHz) until total_pw_us │ LOW
 *
 *   • total_pw_us outside [PH_PW_MIN_US .. PH_PW_MAX_US] → refused (no pulse).
 *   • peak phase is clipped to total_pw_us (a short pulse is all-peak).
 *   • timing uses esp_timer_get_time() (1 µs, works with interrupts masked),
 *     so the pulse END is exact even if a chop step overshoots.
 *   • interrupts are masked for the whole pulse (≤ 5 ms by the window above)
 *     — see the blocking-budget note in the .ino header.
 *   • the output is ALWAYS driven LOW on exit.
 *
 * ⚠ Bench-verify with an oscilloscope on GPIO26 (debug marker) and the coil
 *   current before connecting a real injector at 24/28 V.
 * ---------------------------------------------------------------------------
 */
#include "injector_driver.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"

const uint32_t COIL_PINS[NUM_COILS] = { COIL1_PIN, COIL2_PIN, COIL3_PIN };

peak_hold_config_t g_ph_config = {
    PH_PEAK_US_DEF,     // peak_us
    PH_HOLD_ON_DEF,     // hold_on_us
    PH_HOLD_OFF_DEF     // hold_off_us
};

void init_debug_pin() {
    pinMode((uint8_t)DEBUG_PIN, OUTPUT);
    digitalWrite((uint8_t)DEBUG_PIN, LOW);
}

void coil_pins_init() {
    for (int i = 0; i < NUM_COILS; i++) {
        pinMode((uint8_t)COIL_PINS[i], OUTPUT);
        digitalWrite((uint8_t)COIL_PINS[i], LOW);
    }
    init_debug_pin();
}

// Busy-wait until an absolute time (µs) — never past `limit`.
static inline void wait_until(int64_t t, int64_t limit) {
    if (t > limit) t = limit;
    while (esp_timer_get_time() < t) { /* spin */ }
}

void fire_peak_hold_pin(uint32_t pin, uint32_t total_pw_us, bool mark_debug) {
    // ── validate ──
    if (total_pw_us < PH_PW_MIN_US || total_pw_us > PH_PW_MAX_US) return;
    if (pin > 31) return;                         // GPIO.out_w1ts covers GPIO0..31
    bool known = false;
    for (int i = 0; i < NUM_COILS; i++) if (COIL_PINS[i] == pin) known = true;
    if (!known) return;                           // only ever drive a coil output

    // snapshot + sanitise config (SET_PH may change it between shots)
    uint32_t peak = g_ph_config.peak_us;
    uint32_t on   = g_ph_config.hold_on_us;
    uint32_t off  = g_ph_config.hold_off_us;
    if (peak > PH_PEAK_US_MAX) peak = PH_PEAK_US_MAX;
    if (peak > total_pw_us)    peak = total_pw_us;
    if (on  < 1) on  = 1;
    if (off < 1) off = 1;
    const uint32_t period = on + off;             // 100 µs default = 10 kHz
    const uint32_t half   = period / 2;

    const uint32_t mask = (1UL << pin);
    const uint32_t dbg  = (1UL << (uint32_t)DEBUG_PIN);

    portDISABLE_INTERRUPTS();
    const int64_t t0  = esp_timer_get_time();
    const int64_t end = t0 + (int64_t)total_pw_us;

    if (mark_debug) GPIO.out_w1ts = dbg;

    // ── PEAK: full voltage, needle snaps open ──
    GPIO.out_w1ts = mask;
    wait_until(t0 + (int64_t)peak, end);

    // ── soft transition: two 50 % cycles at the chop period ──
    int64_t t = t0 + (int64_t)peak;
    for (int k = 0; k < 2 && t < end; k++) {
        GPIO.out_w1tc = mask;  t += half;              wait_until(t, end);
        if (t >= end) break;
        GPIO.out_w1ts = mask;  t += (period - half);   wait_until(t, end);
    }

    // ── HOLD: chop on/off until the total width is reached ──
    while (t < end) {
        GPIO.out_w1ts = mask;  t += on;   wait_until(t, end);
        if (t >= end) break;
        GPIO.out_w1tc = mask;  t += off;  wait_until(t, end);
    }

    // ── always end LOW ──
    GPIO.out_w1tc = mask;
    if (mark_debug) GPIO.out_w1tc = dbg;
    portENABLE_INTERRUPTS();
}

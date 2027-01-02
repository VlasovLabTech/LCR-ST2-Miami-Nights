#pragma once
#include <stdint.h>
#include <stdbool.h>
/* Upper flag bits extend the existing 64-byte report without moving fields. */
enum {
    REPORT_SORT_WAIT=1u<<11, REPORT_SORT_PASS=1u<<12, REPORT_SORT_FAIL=1u<<13,
    REPORT_VL_ACTIVE=1u<<14
};
typedef struct {
    uint32_t magic, seq, ms, count;
    uint8_t page, selected, detected, status, fi, level, speed, method, state, reverse;
    uint16_t flags, battery;
    uint8_t unit, calibration;
    float value, min, max, r, x, z, d, q; // D: r,x,z carry IF,IR,VR. Sort: d,q = nominal,tolerance
} Report;
_Static_assert(sizeof(Report)==64, "ST2B report");
void link_set(bool enabled, bool export_cal, uint32_t now);
void link_poll(uint32_t now);
void link_publish(const Report *p);
bool link_host(void);
bool link_fresh_sof(uint32_t now);
bool link_recording(void);
bool remote_request(const uint32_t words[12],uint32_t now);
bool remote_reply(uint32_t words[16]);
void remote_flush(void);
uint32_t crc32(const void *, unsigned);

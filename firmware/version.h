#ifndef ST2_VERSION_H
#define ST2_VERSION_H
/* Shared by About, the USB device release, build manifest and report.
 * The ST2B/SCP1 payload layouts and the persistent schema are independent. */
#define ST2_MAJOR 1
#define ST2_MINOR 10
#define ST2_STRING_1(n) #n
#define ST2_STRING(n) ST2_STRING_1(n)
#define ST2_BADGE "2.1"
#define ST2_TITLE "V" ST2_BADGE
#define ST2_PATCH 0
#define ST2_RELEASE ST2_STRING(ST2_MAJOR) "." ST2_STRING(ST2_MINOR) "." ST2_STRING(ST2_PATCH) " RC3"
// USB 0191 already identifies 1.9.b. Keep the device revision independent.
#define ST2_BCD 0x0203
#endif

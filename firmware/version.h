#ifndef ST2_VERSION_H
#define ST2_VERSION_H
/* About and the title derive from one product version. The USB device
 * revision is BCD. ST2B/SCP03 and saved settings are unchanged. */
#define ST2_MAJOR 2
#define ST2_MINOR 1
#define ST2_PATCH 3
#define ST2_STRING_1(n) #n
#define ST2_STRING(n) ST2_STRING_1(n)
#define ST2_RELEASE ST2_STRING(ST2_MAJOR) "." ST2_STRING(ST2_MINOR) "." ST2_STRING(ST2_PATCH)
#define ST2_TITLE "V" ST2_RELEASE
#define ST2_BCD 0x0213
#endif

#ifndef FIRMWARE_VERSION_H
#define FIRMWARE_VERSION_H

#define H863_DEVICE_MODEL "EKO10"

#if defined(H863_APP) && !defined(H863_HWTEST)
#define H863_APP_VERSION "V0.11"
#define H863_FIRMWARE_VERSION H863_APP_VERSION
#define H863_FIRMWARE_KIND "APP"
#elif defined(H863_HWTEST) && !defined(H863_APP)
#define H863_HWTEST_VERSION "V0.16"
#define H863_FIRMWARE_VERSION H863_HWTEST_VERSION
#define H863_FIRMWARE_KIND "HWTEST"
#else
#error "Exactly one firmware application must be selected"
#endif

#endif

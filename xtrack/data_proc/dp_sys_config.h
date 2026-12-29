/**
 * @file  dp_sys_config.h
 * @brief DataProc node -- SysConfig, runtime settings with persisted defaults
 *
 * Mirrors upstream X-Track's SysConfig node: the default map centre is a
 * configuration value, not a hard-coded page constant.  When the GPS has no
 * valid fix the map page shows the configured default location, exactly like
 * upstream's LiveMapModel::GetGPS_Info() does.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float longitude; /**< Default / last known map centre longitude (degrees) */
    float latitude;  /**< Default / last known map centre latitude (degrees) */
} sys_config_info_t;

/** Compile-time defaults: Wuhan, matching the offline map dataset (wuhan-level18). */
#define SYS_CONFIG_DEFAULT_LONGITUDE 114.3055f
#define SYS_CONFIG_DEFAULT_LATITUDE  30.5928f

/** Initialise the SysConfig node (creates the account, publishes defaults). */
void dp_sys_config_init(account_t *account);

#ifdef __cplusplus
}
#endif

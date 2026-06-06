/**
 * @file       fpm.c
 * @brief      FingerPrint Module (fpm) Library
 *
 *             Sensor-agnostic fingerprint library. The concrete sensor driver
 *             is selected at compile time via the FPM_SENSOR CMake option.
 *
 * @author     Tom Christ
 * @copyright  Copyright (c) 2026 Tom Christ; MIT License
 * @date       2026-06-04
 *
 * @version    0.1  Initial Version
 */
/******************************************************************************/
/*** Include files                                                            */
/******************************************************************************/
#include "fpm.h"           /* own header */
#include "sensor_driver.h" /* HAL interface */
#include <stddef.h>        /* NULL */

/******************************************************************************/
/*** Macros and Defines                                                       */
/******************************************************************************/
/**
 * @brief Macro to return on error
 *
 * A variable 'res' of type fpm_RC_t must be defined in the scope.
 *
 * @param x expression returning fpm_RC_t
 */
#define RETURN_ON_ERR(x)  \
  {                       \
    res = x;              \
    if (res != FPM_RC_OK) \
    {                     \
      return res;         \
    }                     \
  }

/******************************************************************************/
/*** Local variables                                                          */
/******************************************************************************/
/**
 * @brief Pointer to the library configuration struct
 */
static const fpm_cfg_t *s_cfg = NULL;

/******************************************************************************/
/*** API function implementation                                              */
/******************************************************************************/

fpm_RC_t fpm_init(const fpm_cfg_t *const i_cfg)
{
  fpm_RC_t res = FPM_RC_ERROR;

  if (i_cfg == NULL)
  {
    return FPM_RC_INVALID_ARG;
  }
  if (i_cfg->uart_write_bytes == NULL || i_cfg->uart_read_bytes == NULL)
  {
    return FPM_RC_INVALID_CFG;
  }

  s_cfg = i_cfg;
  RETURN_ON_ERR(sd_init(i_cfg));
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t fpm_test_communication(void)
{
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_test_communication();
}
/******************************************************************************/

fpm_RC_t fpm_enroll_scan(uint8_t i_scan_num)
{
  if (i_scan_num != 1 && i_scan_num != 2)
  {
    return FPM_RC_INVALID_ARG;
  }
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_enroll_scan(i_scan_num);
}
/******************************************************************************/

fpm_RC_t fpm_enroll_commit(uint16_t *const o_id)
{
  if (o_id == NULL)
  {
    return FPM_RC_INVALID_ARG;
  }
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_enroll_commit(o_id);
}
/******************************************************************************/

fpm_RC_t fpm_scan_fingerprint(uint16_t *const o_id, uint16_t *const o_score)
{
  if (o_id == NULL || o_score == NULL)
  {
    return FPM_RC_INVALID_ARG;
  }
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_scan_fingerprint(o_id, o_score);
}
/******************************************************************************/

fpm_RC_t fpm_write_fingerprint_meta(uint16_t i_id,
                                    const fpm_fingerprint_meta_t *const i_meta)
{
  if (i_id > FPM_META_MAX_ID || i_meta == NULL)
  {
    return FPM_RC_INVALID_ARG;
  }
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_write_fingerprint_meta(i_id, i_meta);
}
/******************************************************************************/

fpm_RC_t fpm_read_fingerprint_meta(uint16_t i_id,
                                   fpm_fingerprint_meta_t *const o_meta)
{
  if (i_id > FPM_META_MAX_ID || o_meta == NULL)
  {
    return FPM_RC_INVALID_ARG;
  }
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_read_fingerprint_meta(i_id, o_meta);
}
/******************************************************************************/

fpm_RC_t fpm_list_fingerprints(fpm_fingerprint_entry_t *const o_entries,
                               uint16_t i_max_entries,
                               uint16_t *const o_count)
{
  if (o_entries == NULL || o_count == NULL)
  {
    return FPM_RC_INVALID_ARG;
  }
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_list_fingerprints(o_entries, i_max_entries, o_count);
}
/******************************************************************************/

fpm_RC_t fpm_delete_fingerprint(uint16_t i_id)
{
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_delete_fingerprint(i_id);
}
/******************************************************************************/

fpm_RC_t fpm_delete_all_fingerprints(void)
{
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_delete_all_fingerprints();
}
/******************************************************************************/

fpm_RC_t fpm_delete_by_uuid(uint8_t i_uuid)
{
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_delete_by_uuid(i_uuid);
}
/******************************************************************************/

fpm_RC_t fpm_set_led(fpm_led_state_t i_state)
{
  if (s_cfg == NULL)
  {
    return FPM_RC_NOT_INITIALIZED;
  }
  return sd_set_led(i_state);
}
/******************************************************************************/

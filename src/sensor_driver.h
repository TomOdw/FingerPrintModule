/**
 * @file       sensor_driver.h
 * @brief      Sensor Driver HAL for the FingerPrint Module (fpm) Library
 *
 *             Declares the interface that every concrete sensor driver must
 *             implement. The active implementation is selected at compile time
 *             via the FPM_SENSOR CMake option.
 *
 * @author     Tom Christ
 * @copyright  Copyright (c) 2026 Tom Christ; MIT License
 * @date       2026-06-04
 *
 * @version    0.1  Initial Version
 */
#ifndef SENSOR_DRIVER_H_
#define SENSOR_DRIVER_H_

/******************************************************************************/
/*** Include files                                                            */
/******************************************************************************/
#include "fpm.h" /* fpm_RC_t, fpm_cfg_t */

/******************************************************************************/
/*** HAL Interface                                                            */
/******************************************************************************/

/******************************************************************************/
/**
 * @brief Initialize the sensor driver
 *
 * @param i_cfg Pointer to the fpm configuration
 *
 * @retval FPM_RC_INVALID_ARG if i_cfg is NULL
 * @retval FPM_RC_ERR_PROTOCOL on sensor communication error during init
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_init(const fpm_cfg_t *const i_cfg);

/******************************************************************************/
/**
 * @brief Test sensor communication
 *
 * @retval FPM_RC_ERR_SENSOR   if the sensor hardware is not operational
 * @retval FPM_RC_ERR_PROTOCOL on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_test_communication(void);

/******************************************************************************/
/**
 * @brief Capture one fingerprint image for enrollment
 *
 * @param i_scan_num Scan index: 1 = first scan, 2 = second scan
 *
 * @retval FPM_RC_ERR_PROTOCOL on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_enroll_scan(uint8_t i_scan_num);

/******************************************************************************/
/**
 * @brief Generate a template from the two enrollment scans and store it
 *
 * @param o_id Pointer to store the assigned template slot index
 *
 * @retval FPM_RC_ERR_PROTOCOL on unexpected sensor response or mismatched scans
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_enroll_commit(uint16_t *const o_id);

/******************************************************************************/
/**
 * @brief Scan a finger and search the flash library for a match
 *
 * @param o_id    Pointer to store the matched template slot index
 * @param o_score Pointer to store the match score
 *
 * @retval FPM_RC_NO_MATCH     if no matching fingerprint was found
 * @retval FPM_RC_ERR_PROTOCOL on unexpected sensor response
 * @retval FPM_RC_OK           on success (match found)
 */
fpm_RC_t sd_scan_fingerprint(uint16_t *const o_id, uint16_t *const o_score);

/******************************************************************************/
/**
 * @brief Delete one fingerprint template from the flash library
 *
 * @param i_id Flash slot index of the template to delete
 *
 * @retval FPM_RC_ERR_SENSOR   if the sensor failed to delete the template
 * @retval FPM_RC_ERR_PROTOCOL on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_delete_fingerprint(uint16_t i_id);

/******************************************************************************/
/**
 * @brief Delete all fingerprint templates from the flash library
 *
 * @retval FPM_RC_ERR_SENSOR   if the sensor failed to clear the library
 * @retval FPM_RC_ERR_PROTOCOL on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_delete_all_fingerprints(void);

/******************************************************************************/
/**
 * @brief Set the sensor LED to a predefined feedback state
 *
 * @param i_state LED feedback state to display
 *
 * @retval FPM_RC_ERR_PROTOCOL on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_set_led(fpm_led_state_t i_state);

#endif /* SENSOR_DRIVER_H_ */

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
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_init(const fpm_cfg_t *const i_cfg);

/******************************************************************************/
/**
 * @brief Test sensor communication
 *
 * @retval FPM_RC_ERR_SENSOR   if the sensor hardware is not operational
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_test_communication(void);

/******************************************************************************/
/**
 * @brief Capture one fingerprint image for enrollment
 *
 * @param i_scan_num Scan index: 1 = first scan, 2 = second scan
 *
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_enroll_scan(uint8_t i_scan_num);

/******************************************************************************/
/**
 * @brief Process the two enrollment scans and store the result
 *
 * @param o_id Pointer to store the assigned storage slot index
 *
 * @retval FPM_RC_ERR_SENSOR        if the sensor could not combine the two scans
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_enroll_commit(uint16_t *const o_id);

/******************************************************************************/
/**
 * @brief Scan a finger and search the flash library for a match
 *
 * @param o_id    Pointer to store the matched fingerprint's slot index
 * @param o_score Pointer to store the match score
 *
 * @retval FPM_RC_NO_MATCH     if no matching fingerprint was found
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success (match found)
 */
fpm_RC_t sd_scan_fingerprint(uint16_t *const o_id, uint16_t *const o_score);

/******************************************************************************/
/**
 * @brief Write (or overwrite) the metadata stored for a fingerprint slot
 *
 * @param i_id   Fingerprint slot index (must be <= FPM_META_MAX_ID)
 * @param i_meta Pointer to the metadata to write
 *
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_write_fingerprint_meta(uint16_t i_id,
                                   const fpm_fingerprint_meta_t *const i_meta);

/******************************************************************************/
/**
 * @brief Read the metadata stored for a fingerprint slot
 *
 * @param i_id   Fingerprint slot index (must be <= FPM_META_MAX_ID)
 * @param o_meta Pointer to store the read metadata
 *
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_read_fingerprint_meta(uint16_t i_id,
                                  fpm_fingerprint_meta_t *const o_meta);

/******************************************************************************/
/**
 * @brief List all stored fingerprints
 *
 * @param o_entries     Buffer to receive the entries
 * @param i_max_entries Capacity of o_entries
 * @param o_count       Pointer to store the number of entries written
 *
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_list_fingerprints(fpm_fingerprint_entry_t *const o_entries,
                              uint16_t i_max_entries,
                              uint16_t *const o_count);

/******************************************************************************/
/**
 * @brief Delete one stored fingerprint from the flash library
 *
 * @param i_id Storage slot index of the fingerprint to delete
 *
 * @retval FPM_RC_ERR_SENSOR   if the sensor failed to delete the fingerprint
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_delete_fingerprint(uint16_t i_id);

/******************************************************************************/
/**
 * @brief Delete all stored fingerprints from the flash library
 *
 * @retval FPM_RC_ERR_SENSOR   if the sensor failed to clear the library
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_delete_all_fingerprints(void);

/******************************************************************************/
/**
 * @brief Delete all fingerprints whose notepad UUID matches i_uuid
 *
 * @param i_uuid UUID to match (7 bits, 0–127)
 *
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_delete_by_uuid(uint8_t i_uuid);

/******************************************************************************/
/**
 * @brief Set the sensor LED to a predefined feedback state
 *
 * @param i_state LED feedback state to display
 *
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t sd_set_led(fpm_led_state_t i_state);

#endif /* SENSOR_DRIVER_H_ */

/**
 * @file       fpm.h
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
#ifndef FPM_H_
#define FPM_H_

/******************************************************************************/
/*** Include files                                                            */
/******************************************************************************/
#include <stdint.h> /* uint*_t */
#include <stddef.h> /* wchar_t */

/******************************************************************************/
/*** Defines                                                                  */
/******************************************************************************/
/**
 * @brief Highest fingerprint ID for which metadata storage is supported
 *
 * The active sensor driver determines where and how metadata is persisted.
 * All metadata functions reject IDs above this value.
 */
#define FPM_META_MAX_ID ((uint16_t)255)

/******************************************************************************/
/*** Types                                                                    */
/******************************************************************************/

/**
 * @brief fpm library return code
 */
typedef enum
{
  FPM_RC_OK = 0,            /**< Success */
  FPM_RC_ERROR,             /**< Unknown / unspecified error */
  FPM_RC_INVALID_ARG,       /**< Invalid function argument */
  FPM_RC_INVALID_CFG,       /**< Invalid configuration struct */
  FPM_RC_NOT_INITIALIZED,   /**< Library not initialized */
  FPM_RC_NO_FINGER,         /**< No finger detected on the sensor */
  FPM_RC_NO_MATCH,          /**< No matching fingerprint found */
  FPM_RC_ERR_COMMUNICATION, /**< Sensor communication failure (UART TX / RX / timeout) */
  FPM_RC_ERR_SENSOR,        /**< Sensor reported a processing error */
} fpm_RC_t;

/**
 * @name fpm function pointer types
 * @{
 */
/**
 * @brief UART write function type
 *
 * Should write i_buf_size bytes from i_buf to the UART.
 *
 * @param i_buf      Pointer to the data to send
 * @param i_buf_size Number of bytes to send
 *
 * @retval FPM_RC_ERR_COMMUNICATION on transmission error
 * @retval FPM_RC_OK               on success
 */
typedef fpm_RC_t (*fpm_uart_write_bytes_func_t)(const uint8_t *const i_buf,
                                                const uint32_t i_buf_size);

/**
 * @brief UART read function type
 *
 * Should read up to i_buf_size bytes from the UART into o_buf.
 * The actual number of bytes read must be stored in o_bytes_read.
 *
 * @param o_buf        Pointer to the buffer to read into
 * @param i_buf_size   Size of o_buf in bytes
 * @param o_bytes_read Pointer to store the number of bytes actually read
 *
 * @retval FPM_RC_ERR_COMMUNICATION on reception error or timeout
 * @retval FPM_RC_OK               on success
 */
typedef fpm_RC_t (*fpm_uart_read_bytes_func_t)(uint8_t *const o_buf,
                                               const uint32_t i_buf_size,
                                               uint32_t *const o_bytes_read);

/**
 * @brief Logging function type
 *
 * Called with log messages if configured in fpm_cfg_t.
 *
 * @param i_msg Pointer to the null-terminated message string
 */
typedef void (*fpm_logging_func_t)(const wchar_t *i_msg);
/** @} */

/**
 * @brief fpm library configuration structure
 */
typedef struct
{
  const fpm_uart_write_bytes_func_t uart_write_bytes; /**< UART write function */
  const fpm_uart_read_bytes_func_t uart_read_bytes;   /**< UART read function */
  const fpm_logging_func_t logging_func;              /**< Optional logging function, can be NULL */
  const void *const sensor_cfg;                       /**< Optional sensor-specific config, can be NULL (uses sensor defaults) */
} fpm_cfg_t;

/**
 * @brief Metadata stored alongside each enrolled fingerprint
 *
 * The active sensor driver is responsible for persisting and retrieving these
 * fields. All fields are unsigned and limited to their respective bit widths.
 */
typedef struct
{
  uint8_t function_code; /**< Application-defined function code (5 bits, 0–31) */
  uint8_t finger_id;     /**< Finger identifier (4 bits, 0–15) */
  uint8_t uuid;          /**< User / entity UUID (7 bits, 0–127) */
} fpm_fingerprint_meta_t;

/**
 * @brief Single entry returned by fpm_list_fingerprints()
 */
typedef struct
{
  uint16_t id;                 /**< Storage slot index */
  fpm_fingerprint_meta_t meta; /**< Associated metadata */
} fpm_fingerprint_entry_t;

/**
 * @brief LED feedback states
 *
 * Semantic states passed to fpm_set_led(). Each state describes WHAT the
 * sensor is doing, not HOW the LED looks. The concrete visual (colour, effect,
 * speed, number of cycles) is chosen by the active sensor driver and may
 * differ between sensors.
 *
 * FPM_LED_OFF is 0 so that a zero-initialised variable means "off".
 */
typedef enum
{
  FPM_LED_OFF = 0,         /**< Turn the LED off */
  FPM_LED_AWAITING_FINGER, /**< Sensor is idle, waiting for a finger to be placed */
  FPM_LED_SCANNING,        /**< Image capture or library search in progress */
  FPM_LED_OP_SUCCESS,      /**< Operation step complete (e.g. first scan captured, remove finger) */
  FPM_LED_SCAN_SUCCESS,    /**< Fingerprint match found — stays on until application turns it off */
  FPM_LED_SCAN_FAILED,     /**< No fingerprint match — stays on until application turns it off */
  FPM_LED_ERROR_1,         /**< Error blink code 1: 1 × (500 ms on / 500 ms off), then off */
  FPM_LED_ERROR_2,         /**< Error blink code 2: 2 × (500 ms on / 500 ms off), then off */
  FPM_LED_ERROR_3,         /**< Error blink code 3: 3 × (500 ms on / 500 ms off), then off */
  FPM_LED_ERROR_4,         /**< Error blink code 4: 4 × (500 ms on / 500 ms off), then off */
  FPM_LED_ERROR_5,         /**< Error blink code 5: 5 × (500 ms on / 500 ms off), then off */
  FPM_LED_DIAG_0,          /**< Diagnostic state 0 */
  FPM_LED_DIAG_1,          /**< Diagnostic state 1 */
  FPM_LED_DIAG_2,          /**< Diagnostic state 2 */
} fpm_led_state_t;

/******************************************************************************/
/*** API Functions                                                            */
/******************************************************************************/

/******************************************************************************/
/**
 * @brief Initialize the fpm library and the underlying sensor driver
 *
 * @param i_cfg Pointer to the fpm configuration
 *
 * @retval FPM_RC_INVALID_ARG      if i_cfg is NULL
 * @retval FPM_RC_INVALID_CFG      if the configuration is invalid
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure during init
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response during init
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_init(const fpm_cfg_t *const i_cfg);

/******************************************************************************/
/**
 * @brief Test sensor communication by sending a handshake and checking the sensor
 *
 * @retval FPM_RC_NOT_INITIALIZED   if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        if the sensor hardware is not operational
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_test_communication(void);

/******************************************************************************/
/**
 * @brief Capture one fingerprint image for enrollment
 *
 * Must be called twice (i_scan_num = 1, then 2) before fpm_enroll_commit().
 * Blocks until a finger is detected on the sensor.
 *
 * @param i_scan_num Scan index: 1 = first scan, 2 = second scan
 *
 * @retval FPM_RC_INVALID_ARG      if i_scan_num is not 1 or 2
 * @retval FPM_RC_NOT_INITIALIZED  if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK                on success (image captured)
 */
fpm_RC_t fpm_enroll_scan(uint8_t i_scan_num);

/******************************************************************************/
/**
 * @brief Process the two enrollment scans and store the result
 *
 * Must be called after two successful fpm_enroll_scan() calls.
 * The assigned storage slot index is returned via o_id.
 *
 * @param o_id Pointer to store the assigned storage slot index
 *
 * @retval FPM_RC_INVALID_ARG      if o_id is NULL
 * @retval FPM_RC_NOT_INITIALIZED  if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        if the sensor could not combine the two scans
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_enroll_commit(uint16_t *const o_id);

/******************************************************************************/
/**
 * @brief Scan a finger and search the flash library for a match
 *
 * Blocks until a finger is detected. On a successful match, the matching
 * storage slot index and match score are written to the output pointers.
 *
 * @param o_id    Pointer to store the matched fingerprint's slot index
 * @param o_score Pointer to store the match score
 *
 * @retval FPM_RC_INVALID_ARG      if o_id or o_score is NULL
 * @retval FPM_RC_NOT_INITIALIZED  if the library is not initialized
 * @retval FPM_RC_NO_MATCH         if no matching fingerprint was found
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK                on success (match found)
 */
fpm_RC_t fpm_scan_fingerprint(uint16_t *const o_id, uint16_t *const o_score);

/******************************************************************************/
/**
 * @brief Write (or overwrite) the metadata stored for a fingerprint slot
 *
 * Called after fpm_enroll_commit() to attach metadata, or standalone to update
 * existing metadata. The storage backend is determined by the active sensor driver.
 *
 * @param i_id   Fingerprint slot index (must be <= FPM_META_MAX_ID)
 * @param i_meta Pointer to the metadata to write
 *
 * @retval FPM_RC_INVALID_ARG      if i_id > FPM_META_MAX_ID or i_meta is NULL
 * @retval FPM_RC_NOT_INITIALIZED  if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_write_fingerprint_meta(uint16_t i_id,
                                    const fpm_fingerprint_meta_t *const i_meta);

/******************************************************************************/
/**
 * @brief Read the metadata stored for a fingerprint slot
 *
 * Called after fpm_scan_fingerprint() to fetch the matched fingerprint's metadata,
 * or standalone for any known fingerprint ID.
 *
 * @param i_id   Fingerprint slot index (must be <= FPM_META_MAX_ID)
 * @param o_meta Pointer to store the read metadata
 *
 * @retval FPM_RC_INVALID_ARG      if i_id > FPM_META_MAX_ID or o_meta is NULL
 * @retval FPM_RC_NOT_INITIALIZED  if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_read_fingerprint_meta(uint16_t i_id,
                                   fpm_fingerprint_meta_t *const o_meta);

/******************************************************************************/
/**
 * @brief List all enrolled fingerprints
 *
 * Queries the sensor for all occupied storage slots and retrieves any stored
 * metadata for each. Every occupied slot produces one entry in ascending ID
 * order; fingerprints enrolled without metadata have all meta fields set to zero.
 *
 * @param o_entries     Buffer to receive the entries
 * @param i_max_entries Capacity of o_entries
 * @param o_count       Pointer to store the number of entries written
 *
 * @retval FPM_RC_INVALID_ARG      if o_entries or o_count is NULL
 * @retval FPM_RC_NOT_INITIALIZED  if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR       on unexpected sensor response
 * @retval FPM_RC_OK               on success
 */
fpm_RC_t fpm_list_fingerprints(fpm_fingerprint_entry_t *const o_entries,
                               uint16_t i_max_entries,
                               uint16_t *const o_count);

/******************************************************************************/
/**
 * @brief Delete one stored fingerprint from the flash library
 *
 * Also clears any stored metadata for that fingerprint if supported by the driver.
 *
 * @param i_id Storage slot index of the fingerprint to delete
 *
 * @retval FPM_RC_NOT_INITIALIZED   if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        if the sensor failed to delete the fingerprint
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_delete_fingerprint(uint16_t i_id);

/******************************************************************************/
/**
 * @brief Delete all stored fingerprints from the flash library
 *
 * Also clears all stored metadata if supported by the driver.
 *
 * @warning Destructive — all stored fingerprints and metadata are permanently erased.
 *
 * @retval FPM_RC_NOT_INITIALIZED   if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        if the sensor failed to clear the library
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_delete_all_fingerprints(void);

/******************************************************************************/
/**
 * @brief Delete all fingerprints whose stored UUID matches i_uuid
 *
 * Searches all stored metadata for entries matching i_uuid, deletes each
 * corresponding fingerprint from flash, and clears its metadata entry.
 *
 * @param i_uuid UUID to match (7 bits, 0–127)
 *
 * @retval FPM_RC_NOT_INITIALIZED   if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK                on success (including when no entries matched)
 */
fpm_RC_t fpm_delete_by_uuid(uint8_t i_uuid);

/******************************************************************************/
/**
 * @brief Set the sensor LED to a predefined feedback state
 *
 * @param i_state LED feedback state to display
 *
 * @retval FPM_RC_NOT_INITIALIZED   if the library is not initialized
 * @retval FPM_RC_ERR_COMMUNICATION on sensor communication failure
 * @retval FPM_RC_ERR_SENSOR        on unexpected sensor response
 * @retval FPM_RC_OK                on success
 */
fpm_RC_t fpm_set_led(fpm_led_state_t i_state);

#endif /* FPM_H_ */

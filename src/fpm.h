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
/*** Types                                                                    */
/******************************************************************************/

/**
 * @brief fpm library return code
 */
typedef enum
{
  FPM_RC_OK = 0,           /**< Success */
  FPM_RC_ERROR,            /**< Unknown / unspecified error */
  FPM_RC_INVALID_ARG,      /**< Invalid function argument */
  FPM_RC_INVALID_CFG,      /**< Invalid configuration struct */
  FPM_RC_NOT_INITIALIZED,  /**< Library not initialized */
  FPM_RC_NO_FINGER,        /**< No finger detected on the sensor */
  FPM_RC_NO_MATCH,         /**< No matching fingerprint found */
  FPM_RC_ERR_UART_TX,      /**< Error during UART transmission */
  FPM_RC_ERR_UART_RX,      /**< Error during UART reception */
  FPM_RC_ERR_UART_TIMEOUT, /**< Timeout during UART reception */
  FPM_RC_ERR_PROTOCOL,     /**< Sensor protocol error */
  FPM_RC_ERR_SENSOR,       /**< Sensor reported an internal error */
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
 * @retval FPM_RC_ERR_UART_TX on transmission error
 * @retval FPM_RC_OK          on success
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
 * @retval FPM_RC_ERR_UART_RX      on reception error
 * @retval FPM_RC_ERR_UART_TIMEOUT on timeout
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
  const fpm_uart_read_bytes_func_t  uart_read_bytes;  /**< UART read function */
  const fpm_logging_func_t          logging_func;     /**< Optional logging function, can be NULL */
  const void *const                 sensor_cfg;       /**< Optional sensor-specific config, can be NULL (uses sensor defaults) */
} fpm_cfg_t;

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
 * @retval FPM_RC_INVALID_ARG if i_cfg is NULL
 * @retval FPM_RC_INVALID_CFG if the configuration is invalid
 * @retval FPM_RC_ERR_PROTOCOL on sensor communication error during init
 * @retval FPM_RC_OK           on success
 */
fpm_RC_t fpm_init(const fpm_cfg_t *const i_cfg);

/******************************************************************************/
/**
 * @brief Test sensor communication by sending a handshake and checking the sensor
 *
 * @retval FPM_RC_NOT_INITIALIZED if the library is not initialized
 * @retval FPM_RC_ERR_SENSOR      if the sensor hardware is not operational
 * @retval FPM_RC_ERR_PROTOCOL    on unexpected sensor response
 * @retval FPM_RC_OK              on success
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
 * @retval FPM_RC_INVALID_ARG     if i_scan_num is not 1 or 2
 * @retval FPM_RC_NOT_INITIALIZED if the library is not initialized
 * @retval FPM_RC_ERR_PROTOCOL    on unexpected sensor response
 * @retval FPM_RC_OK              on success (image captured)
 */
fpm_RC_t fpm_enroll_scan(uint8_t i_scan_num);

/******************************************************************************/
/**
 * @brief Generate a template from the two enrollment scans and store it
 *
 * Must be called after two successful fpm_enroll_scan() calls.
 * The assigned flash slot index is returned via o_id.
 *
 * @param o_id Pointer to store the assigned template slot index
 *
 * @retval FPM_RC_INVALID_ARG     if o_id is NULL
 * @retval FPM_RC_NOT_INITIALIZED if the library is not initialized
 * @retval FPM_RC_ERR_PROTOCOL    on unexpected sensor response or mismatched scans
 * @retval FPM_RC_OK              on success
 */
fpm_RC_t fpm_enroll_commit(uint16_t *const o_id);

/******************************************************************************/
/**
 * @brief Scan a finger and search the flash library for a match
 *
 * Blocks until a finger is detected. On a successful match, the matching
 * template slot index and match score are written to the output pointers.
 *
 * @param o_id    Pointer to store the matched template slot index
 * @param o_score Pointer to store the match score
 *
 * @retval FPM_RC_INVALID_ARG     if o_id or o_score is NULL
 * @retval FPM_RC_NOT_INITIALIZED if the library is not initialized
 * @retval FPM_RC_NO_MATCH        if no matching fingerprint was found
 * @retval FPM_RC_ERR_PROTOCOL    on unexpected sensor response
 * @retval FPM_RC_OK              on success (match found)
 */
fpm_RC_t fpm_scan_fingerprint(uint16_t *const o_id, uint16_t *const o_score);

/******************************************************************************/
/**
 * @brief Delete one fingerprint template from the flash library
 *
 * @param i_id Flash slot index of the template to delete
 *
 * @retval FPM_RC_NOT_INITIALIZED if the library is not initialized
 * @retval FPM_RC_ERR_SENSOR      if the sensor failed to delete the template
 * @retval FPM_RC_ERR_PROTOCOL    on unexpected sensor response
 * @retval FPM_RC_OK              on success
 */
fpm_RC_t fpm_delete_fingerprint(uint16_t i_id);

/******************************************************************************/
/**
 * @brief Delete all fingerprint templates from the flash library
 *
 * @warning Destructive — all stored templates are permanently erased.
 *
 * @retval FPM_RC_NOT_INITIALIZED if the library is not initialized
 * @retval FPM_RC_ERR_SENSOR      if the sensor failed to clear the library
 * @retval FPM_RC_ERR_PROTOCOL    on unexpected sensor response
 * @retval FPM_RC_OK              on success
 */
fpm_RC_t fpm_delete_all_fingerprints(void);

/******************************************************************************/
/**
 * @brief Set the sensor LED to a predefined feedback state
 *
 * @param i_state LED feedback state to display
 *
 * @retval FPM_RC_NOT_INITIALIZED if the library is not initialized
 * @retval FPM_RC_ERR_PROTOCOL    on unexpected sensor response
 * @retval FPM_RC_OK              on success
 */
fpm_RC_t fpm_set_led(fpm_led_state_t i_state);

#endif /* FPM_H_ */

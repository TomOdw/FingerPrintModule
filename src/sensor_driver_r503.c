/**
 * @file       sensor_driver_r503.c
 * @brief      R503 Sensor Driver for the FingerPrint Module (fpm) Library
 *
 *             Implements the sensor_driver.h HAL using the r503 driver.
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
#include "sensor_driver.h"          /* own interface */
#include "sensor_driver_r503_cfg.h" /* fpm_r503_cfg_t */
#include "fpm.h"                    /* fpm_RC_t, fpm_cfg_t */
#include "r503.h"                   /* r503 driver */
#include <stddef.h>                 /* NULL */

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
#define RETURN_ON_ERR(x) {res = x; if (res != FPM_RC_OK){return res;}}

/**
 * @brief Search start index and count used for fingerprint identification
 */
#define SD_R503_SEARCH_START    ((uint16_t)0)
#define SD_R503_SEARCH_NUM      ((uint16_t)1000) /**< Scan search range */

/**
 * @brief Notepad layout constants
 */
#define SD_R503_NOTEPAD_MAX_ID   ((uint16_t)255) /**< Highest ID in notepad range */
#define SD_R503_NOTEPAD_PAGE_CNT ((uint8_t)16)   /**< Total notepad pages */
#define SD_R503_NOTEPAD_PAGE_SZ  ((uint8_t)32)   /**< Bytes per notepad page */
#define SD_R503_IDS_PER_PAGE     ((uint8_t)16)   /**< Template IDs stored per page */

/**
 * @brief Flash speed value that approximates 500 ms on / 500 ms off per cycle
 *
 * The R503 speed range is 0 (fastest) to 255 (slowest). Adjust this value
 * empirically if the actual on/off period on the hardware differs.
 */
#define R503_BLINK_SPEED_500MS ((uint8_t)150)

/******************************************************************************/
/*** Types                                                                    */
/******************************************************************************/

/**
 * @brief R503-specific visual LED modes
 *
 * Each entry describes what the aura ring looks like on the R503 hardware.
 * A future sensor driver replaces this enum, s_led_params[], and
 * s_led_state_map[] with its own hardware-specific equivalents.
 */
typedef enum
{
  R503_LED_MODE_OFF = 0,          /**< LED off */
  R503_LED_MODE_BREATH_BLUE,      /**< Blue slow breathing — passive waiting */
  R503_LED_MODE_FLASH_BLUE_FAST,  /**< Blue rapid flash — actively processing */
  R503_LED_MODE_PULSE_BLUE,       /**< Single blue breath pulse — step done, remove finger */
  R503_LED_MODE_SOLID_BLUE,       /**< Solid blue — match confirmed, stays on until app turns off */
  R503_LED_MODE_SOLID_RED,        /**< Solid red — scan failed, stays on until app turns off */
  R503_LED_MODE_BLINK_RED_1,      /**< Red blink x1: 500 ms on / 500 ms off, then off */
  R503_LED_MODE_BLINK_RED_2,      /**< Red blink x2: 500 ms on / 500 ms off, then off */
  R503_LED_MODE_BLINK_RED_3,      /**< Red blink x3: 500 ms on / 500 ms off, then off */
  R503_LED_MODE_BLINK_RED_4,      /**< Red blink x4: 500 ms on / 500 ms off, then off */
  R503_LED_MODE_BLINK_RED_5,      /**< Red blink x5: 500 ms on / 500 ms off, then off */
  R503_LED_MODE_FLASH_PURPLE,     /**< Purple flash — diagnostic state 1 */
  R503_LED_MODE_BREATH_PURPLE,    /**< Purple slow breathing — diagnostic state 2 */
  R503_LED_MODE_COUNT,
} r503_led_mode_t;

/**
 * @brief R503 hardware parameters for each r503_led_mode_t
 */
typedef struct
{
  r503_led_cmd_t   cmd;    /**< LED effect */
  uint8_t          speed;  /**< Effect speed: 0 = fastest, 255 = slowest */
  r503_led_color_t color;  /**< LED colour */
  uint8_t          cycles; /**< Number of effect cycles; 0 = infinite */
} r503_led_params_t;

/******************************************************************************/
/*** Local variables                                                          */
/******************************************************************************/
/**
 * @brief Pointer to the fpm configuration, stored on sd_init
 */
static const fpm_cfg_t *s_fpm_cfg = NULL;

/**
 * @brief r503 configuration, filled from fpm_cfg_t.sensor_cfg during sd_init
 */
static r503_cfg_t s_r503_cfg = {0};

/**
 * @brief R503 hardware parameters for each r503_led_mode_t
 */
static const r503_led_params_t s_led_params[R503_LED_MODE_COUNT] = {
  [R503_LED_MODE_OFF]            = { R503_LED_CMD_OFF,    0,                   R503_LED_COLOR_BLUE,   0 },
  [R503_LED_MODE_BREATH_BLUE]    = { R503_LED_CMD_BREATH, 100,                 R503_LED_COLOR_BLUE,   0 },
  [R503_LED_MODE_FLASH_BLUE_FAST]= { R503_LED_CMD_FLASH,   30,                 R503_LED_COLOR_BLUE,   0 },
  [R503_LED_MODE_PULSE_BLUE]     = { R503_LED_CMD_BREATH,  80,                 R503_LED_COLOR_BLUE,   1 },
  [R503_LED_MODE_SOLID_BLUE]     = { R503_LED_CMD_ON,       0,                 R503_LED_COLOR_BLUE,   0 },
  [R503_LED_MODE_SOLID_RED]      = { R503_LED_CMD_ON,       0,                 R503_LED_COLOR_RED,    0 },
  [R503_LED_MODE_BLINK_RED_1]    = { R503_LED_CMD_FLASH,  R503_BLINK_SPEED_500MS, R503_LED_COLOR_RED, 1 },
  [R503_LED_MODE_BLINK_RED_2]    = { R503_LED_CMD_FLASH,  R503_BLINK_SPEED_500MS, R503_LED_COLOR_RED, 2 },
  [R503_LED_MODE_BLINK_RED_3]    = { R503_LED_CMD_FLASH,  R503_BLINK_SPEED_500MS, R503_LED_COLOR_RED, 3 },
  [R503_LED_MODE_BLINK_RED_4]    = { R503_LED_CMD_FLASH,  R503_BLINK_SPEED_500MS, R503_LED_COLOR_RED, 4 },
  [R503_LED_MODE_BLINK_RED_5]    = { R503_LED_CMD_FLASH,  R503_BLINK_SPEED_500MS, R503_LED_COLOR_RED, 5 },
  [R503_LED_MODE_FLASH_PURPLE]   = { R503_LED_CMD_FLASH,  100,                 R503_LED_COLOR_PURPLE, 0 },
  [R503_LED_MODE_BREATH_PURPLE]  = { R503_LED_CMD_BREATH, 100,                 R503_LED_COLOR_PURPLE, 0 },
};

/**
 * @brief Maps each fpm_led_state_t to an R503 visual mode
 *
 * Edit this table to change how a semantic state looks on the R503 without
 * touching sd_set_led() or s_led_params[].
 */
static const r503_led_mode_t s_led_state_map[] = {
  [FPM_LED_OFF]             = R503_LED_MODE_OFF,
  [FPM_LED_AWAITING_FINGER] = R503_LED_MODE_BREATH_BLUE,
  [FPM_LED_SCANNING]        = R503_LED_MODE_FLASH_BLUE_FAST,
  [FPM_LED_OP_SUCCESS]      = R503_LED_MODE_PULSE_BLUE,
  [FPM_LED_SCAN_SUCCESS]    = R503_LED_MODE_SOLID_BLUE,
  [FPM_LED_SCAN_FAILED]     = R503_LED_MODE_SOLID_RED,
  [FPM_LED_ERROR_1]         = R503_LED_MODE_BLINK_RED_1,
  [FPM_LED_ERROR_2]         = R503_LED_MODE_BLINK_RED_2,
  [FPM_LED_ERROR_3]         = R503_LED_MODE_BLINK_RED_3,
  [FPM_LED_ERROR_4]         = R503_LED_MODE_BLINK_RED_4,
  [FPM_LED_ERROR_5]         = R503_LED_MODE_BLINK_RED_5,
  [FPM_LED_DIAG_1]          = R503_LED_MODE_FLASH_PURPLE,
  [FPM_LED_DIAG_2]          = R503_LED_MODE_BREATH_PURPLE,
};

/******************************************************************************/
/*** Local function prototypes                                                */
/******************************************************************************/
static r503_RC_t uart_write_wrapper(const uint8_t *const i_buf,
                                    const uint32_t i_buf_size);
static r503_RC_t uart_read_wrapper(uint8_t *const o_buf,
                                   const uint32_t i_buf_size,
                                   uint32_t *const o_bytes_read);
static fpm_RC_t  rc_map(r503_RC_t i_rc);
static void      notepad_encode(const fpm_fingerprint_meta_t *const i_meta,
                                uint8_t o_buf[2]);
static void      notepad_decode(const uint8_t i_buf[2],
                                fpm_fingerprint_meta_t *const o_meta);
static fpm_RC_t  notepad_clear_id(uint16_t i_id);
static fpm_RC_t  notepad_write_id(uint16_t i_id,
                                  const fpm_fingerprint_meta_t *const i_meta);
static fpm_RC_t  notepad_read_id(uint16_t i_id,
                                 fpm_fingerprint_meta_t *const o_meta);
static fpm_RC_t  find_first_free_slot(uint16_t *const o_id);  /* used by sd_enroll_commit */

/******************************************************************************/
/*** Local function implementation                                            */
/******************************************************************************/

static r503_RC_t uart_write_wrapper(const uint8_t *const i_buf,
                                    const uint32_t i_buf_size)
{
  if (s_fpm_cfg->uart_write_bytes(i_buf, i_buf_size) != FPM_RC_OK)
  {
    return R503_RC_ERR_UART_TX;
  }
  return R503_RC_OK;
}
/******************************************************************************/

static r503_RC_t uart_read_wrapper(uint8_t *const o_buf,
                                   const uint32_t i_buf_size,
                                   uint32_t *const o_bytes_read)
{
  switch (s_fpm_cfg->uart_read_bytes(o_buf, i_buf_size, o_bytes_read))
  {
  case FPM_RC_OK:
    return R503_RC_OK;
  case FPM_RC_ERR_COMMUNICATION:
    return R503_RC_ERR_UART_TIMEOUT;
  default:
    return R503_RC_ERR_UART_RX;
  }
}
/******************************************************************************/

static fpm_RC_t rc_map(r503_RC_t i_rc)
{
  switch (i_rc)
  {
  case R503_RC_OK:               return FPM_RC_OK;
  case R503_RC_ERROR:            return FPM_RC_ERR_SENSOR;
  case R503_RC_INVALID_ARG:      return FPM_RC_INVALID_ARG;
  case R503_RC_INVALID_CFG:      return FPM_RC_INVALID_CFG;
  case R503_RC_NOT_INITIALIZED:  return FPM_RC_NOT_INITIALIZED;
  case R503_RC_ERR_UART_TX:        return FPM_RC_ERR_COMMUNICATION;
  case R503_RC_ERR_UART_RX:        return FPM_RC_ERR_COMMUNICATION;
  case R503_RC_ERR_UART_TIMEOUT:   return FPM_RC_ERR_COMMUNICATION;
  case R503_RC_ERR_WRONG_PASSWORD: return FPM_RC_INVALID_CFG;
  default:                         return FPM_RC_ERR_SENSOR;
  }
}
/******************************************************************************/

static void notepad_encode(const fpm_fingerprint_meta_t *const i_meta,
                           uint8_t o_buf[2])
{
  uint16_t word = (uint16_t)(((uint16_t)(i_meta->function_code & 0x1Fu) << 11)
                           | ((uint16_t)(i_meta->finger_id     & 0x0Fu) <<  7)
                           | ((uint16_t)(i_meta->uuid          & 0x7Fu) <<  0));
  o_buf[0] = (uint8_t)((word >> 8) & 0xFFu);
  o_buf[1] = (uint8_t)((word >> 0) & 0xFFu);
}
/******************************************************************************/

static void notepad_decode(const uint8_t i_buf[2],
                           fpm_fingerprint_meta_t *const o_meta)
{
  uint16_t word       = (uint16_t)(((uint16_t)i_buf[0] << 8) | i_buf[1]);
  o_meta->function_code = (uint8_t)((word >> 11) & 0x1Fu);
  o_meta->finger_id     = (uint8_t)((word >>  7) & 0x0Fu);
  o_meta->uuid          = (uint8_t)((word >>  0) & 0x7Fu);
}
/******************************************************************************/

static fpm_RC_t notepad_clear_id(uint16_t i_id)
{
  fpm_RC_t res      = FPM_RC_ERROR;
  uint8_t  page     = (uint8_t)(i_id / SD_R503_IDS_PER_PAGE);
  uint8_t  offset   = (uint8_t)((i_id % SD_R503_IDS_PER_PAGE) * 2u);
  uint8_t  buf[SD_R503_NOTEPAD_PAGE_SZ];

  RETURN_ON_ERR(rc_map(r503_read_note_pad(page, buf, sizeof(buf))));
  buf[offset]     = 0x00u;
  buf[offset + 1] = 0x00u;
  RETURN_ON_ERR(rc_map(r503_write_note_pad(page, buf, sizeof(buf))));
  return FPM_RC_OK;
}
/******************************************************************************/

static fpm_RC_t notepad_write_id(uint16_t i_id,
                                 const fpm_fingerprint_meta_t *const i_meta)
{
  fpm_RC_t res    = FPM_RC_ERROR;
  uint8_t  page   = (uint8_t)(i_id / SD_R503_IDS_PER_PAGE);
  uint8_t  offset = (uint8_t)((i_id % SD_R503_IDS_PER_PAGE) * 2u);
  uint8_t  buf[SD_R503_NOTEPAD_PAGE_SZ];

  RETURN_ON_ERR(rc_map(r503_read_note_pad(page, buf, sizeof(buf))));
  notepad_encode(i_meta, &buf[offset]);
  RETURN_ON_ERR(rc_map(r503_write_note_pad(page, buf, sizeof(buf))));
  return FPM_RC_OK;
}
/******************************************************************************/

static fpm_RC_t notepad_read_id(uint16_t i_id,
                                fpm_fingerprint_meta_t *const o_meta)
{
  fpm_RC_t res    = FPM_RC_ERROR;
  uint8_t  page   = (uint8_t)(i_id / SD_R503_IDS_PER_PAGE);
  uint8_t  offset = (uint8_t)((i_id % SD_R503_IDS_PER_PAGE) * 2u);
  uint8_t  buf[SD_R503_NOTEPAD_PAGE_SZ];

  RETURN_ON_ERR(rc_map(r503_read_note_pad(page, buf, sizeof(buf))));
  notepad_decode(&buf[offset], o_meta);
  return FPM_RC_OK;
}
/******************************************************************************/

static fpm_RC_t find_first_free_slot(uint16_t *const o_id)
{
  fpm_RC_t res = FPM_RC_ERROR;
  uint8_t  index_buf[32];

  /* Index table page 0 covers template slots 0–255 (one bit per slot) */
  RETURN_ON_ERR(rc_map(r503_read_index_table(0, index_buf, sizeof(index_buf))));

  for (uint8_t byte_idx = 0; byte_idx < 32u; byte_idx++)
  {
    for (uint8_t bit_idx = 0; bit_idx < 8u; bit_idx++)
    {
      if ((index_buf[byte_idx] & (1u << bit_idx)) == 0u)
      {
        *o_id = (uint16_t)((uint16_t)byte_idx * 8u + bit_idx);
        return FPM_RC_OK;
      }
    }
  }
  return FPM_RC_ERROR; /* all 256 slots occupied */
}
/******************************************************************************/

/******************************************************************************/
/*** HAL implementation                                                       */
/******************************************************************************/

fpm_RC_t sd_init(const fpm_cfg_t *const i_cfg)
{
  fpm_RC_t res = FPM_RC_ERROR;

  if (i_cfg == NULL)
  {
    return FPM_RC_INVALID_ARG;
  }

  /* store fpm cfg first — the UART wrappers read it on every r503 call */
  s_fpm_cfg = i_cfg;

  /* populate r503 config from sensor_cfg, falling back to factory defaults */
  if (i_cfg->sensor_cfg != NULL)
  {
    const fpm_r503_cfg_t *r503_cfg = (const fpm_r503_cfg_t *)i_cfg->sensor_cfg;
    s_r503_cfg.module_address  = r503_cfg->module_address;
    s_r503_cfg.module_password = r503_cfg->module_password;
  }
  else
  {
    s_r503_cfg.module_address  = R503_DEFAULT_ADDRESS;
    s_r503_cfg.module_password = R503_DEFAULT_PASSWORD;
  }
  s_r503_cfg.uart_write_bytes = uart_write_wrapper;
  s_r503_cfg.uart_read_bytes  = uart_read_wrapper;
  s_r503_cfg.logging_func     = NULL;

  res = rc_map(r503_init(&s_r503_cfg));
  if (res != FPM_RC_OK)
  {
    return res;
  }

  RETURN_ON_ERR(rc_map(r503_verify_password()));
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_test_communication(void)
{
  fpm_RC_t res = FPM_RC_ERROR;

  RETURN_ON_ERR(rc_map(r503_hand_shake()));
  RETURN_ON_ERR(rc_map(r503_check_sensor()));
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_enroll_scan(uint8_t i_scan_num)
{
  fpm_RC_t          res    = FPM_RC_ERROR;
  r503_char_buf_id_t buf_id = (i_scan_num == 1) ? R503_CHAR_BUF_ID_1 : R503_CHAR_BUF_ID_2;

  RETURN_ON_ERR(rc_map(r503_collect_image_ex()));
  RETURN_ON_ERR(rc_map(r503_img_to_char_file(buf_id)));
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_enroll_commit(uint16_t *const o_id)
{
  fpm_RC_t res = FPM_RC_ERROR;
  uint16_t id  = 0;

  RETURN_ON_ERR(rc_map(r503_generate_template()));
  RETURN_ON_ERR(find_first_free_slot(&id));
  RETURN_ON_ERR(rc_map(r503_store_template(id, R503_CHAR_BUF_ID_1)));

  *o_id = id;
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_scan_fingerprint(uint16_t *const o_id, uint16_t *const o_score)
{
  fpm_RC_t  res      = FPM_RC_ERROR;
  r503_RC_t r503_res;

  RETURN_ON_ERR(rc_map(r503_collect_image_ex()));
  RETURN_ON_ERR(rc_map(r503_img_to_char_file(R503_CHAR_BUF_ID_1)));

  r503_res = r503_search(o_id, o_score, R503_CHAR_BUF_ID_1,
                         SD_R503_SEARCH_START, SD_R503_SEARCH_NUM);
  if (r503_res == R503_RC_ERR_PROTOCOL)
  {
    return FPM_RC_NO_MATCH;
  }
  return rc_map(r503_res);
}
/******************************************************************************/

fpm_RC_t sd_write_fingerprint_meta(uint16_t i_id,
                                 const fpm_fingerprint_meta_t *const i_meta)
{
  return notepad_write_id(i_id, i_meta);
}
/******************************************************************************/

fpm_RC_t sd_read_fingerprint_meta(uint16_t i_id,
                                fpm_fingerprint_meta_t *const o_meta)
{
  return notepad_read_id(i_id, o_meta);
}
/******************************************************************************/

fpm_RC_t sd_list_fingerprints(fpm_fingerprint_entry_t *const o_entries,
                            uint16_t i_max_entries,
                            uint16_t *const o_count)
{
  fpm_RC_t res     = FPM_RC_ERROR;
  uint16_t found   = 0;
  uint8_t  index_buf[32];
  uint8_t  notepad[SD_R503_NOTEPAD_PAGE_CNT][SD_R503_NOTEPAD_PAGE_SZ];

  RETURN_ON_ERR(rc_map(r503_read_index_table(0, index_buf, sizeof(index_buf))));

  for (uint8_t page = 0; page < SD_R503_NOTEPAD_PAGE_CNT; page++)
  {
    RETURN_ON_ERR(rc_map(r503_read_note_pad(page, notepad[page], SD_R503_NOTEPAD_PAGE_SZ)));
  }

  for (uint16_t id = 0; id < 256u && found < i_max_entries; id++)
  {
    if ((index_buf[id / 8u] & (1u << (id % 8u))) == 0u)
    {
      continue; /* slot not occupied */
    }

    uint8_t page   = (uint8_t)(id / SD_R503_IDS_PER_PAGE);
    uint8_t offset = (uint8_t)((id % SD_R503_IDS_PER_PAGE) * 2u);

    o_entries[found].id = id;
    if (notepad[page][offset] != 0x00u || notepad[page][offset + 1u] != 0x00u)
    {
      notepad_decode(&notepad[page][offset], &o_entries[found].meta);
    }
    else
    {
      o_entries[found].meta = (fpm_fingerprint_meta_t){0};
    }
    found++;
  }

  *o_count = found;
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_delete_fingerprint(uint16_t i_id)
{
  fpm_RC_t res = FPM_RC_ERROR;

  RETURN_ON_ERR(rc_map(r503_delete_template(i_id, 1)));

  /* clear the notepad entry if the ID is within the covered range */
  if (i_id <= SD_R503_NOTEPAD_MAX_ID)
  {
    RETURN_ON_ERR(notepad_clear_id(i_id));
  }
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_delete_all_fingerprints(void)
{
  fpm_RC_t  res      = FPM_RC_ERROR;
  r503_RC_t r503_res = r503_delete_all_templates();
  if (r503_res == R503_RC_ERROR)
  {
    return FPM_RC_ERR_SENSOR;
  }
  res = rc_map(r503_res);
  if (res != FPM_RC_OK)
  {
    return res;
  }

  /* clear all notepad pages */
  static const uint8_t zero_page[SD_R503_NOTEPAD_PAGE_SZ] = {0};
  for (uint8_t page = 0; page < SD_R503_NOTEPAD_PAGE_CNT; page++)
  {
    RETURN_ON_ERR(rc_map(r503_write_note_pad(page, zero_page,
                                             sizeof(zero_page))));
  }
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_delete_by_uuid(uint8_t i_uuid)
{
  fpm_RC_t res = FPM_RC_ERROR;
  uint8_t  buf[SD_R503_NOTEPAD_PAGE_SZ];

  for (uint8_t page = 0; page < SD_R503_NOTEPAD_PAGE_CNT; page++)
  {
    RETURN_ON_ERR(rc_map(r503_read_note_pad(page, buf, sizeof(buf))));

    for (uint8_t slot = 0; slot < SD_R503_IDS_PER_PAGE; slot++)
    {
      uint8_t  offset = (uint8_t)(slot * 2u);
      uint16_t word   = (uint16_t)(((uint16_t)buf[offset] << 8) | buf[offset + 1]);
      if (word == 0x0000u)
      {
        continue;
      }
      if ((uint8_t)(word & 0x7Fu) != i_uuid)
      {
        continue;
      }

      uint16_t template_id = (uint16_t)((uint16_t)page * SD_R503_IDS_PER_PAGE + slot);
      RETURN_ON_ERR(rc_map(r503_delete_template(template_id, 1)));
      buf[offset]     = 0x00u;
      buf[offset + 1] = 0x00u;
    }

    /* write back the page (with any cleared entries) */
    RETURN_ON_ERR(rc_map(r503_write_note_pad(page, buf, sizeof(buf))));
  }
  return FPM_RC_OK;
}
/******************************************************************************/

fpm_RC_t sd_set_led(fpm_led_state_t i_state)
{
  if ((uint32_t)i_state >= (uint32_t)(sizeof(s_led_state_map) / sizeof(s_led_state_map[0])))
  {
    return FPM_RC_INVALID_ARG;
  }

  const r503_led_mode_t    mode = s_led_state_map[i_state];
  const r503_led_params_t *p    = &s_led_params[mode];

  return rc_map(r503_aura_led_config(p->cmd, p->speed, p->color, p->cycles));
}
/******************************************************************************/

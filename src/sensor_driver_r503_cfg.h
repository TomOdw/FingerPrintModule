/**
 * @file       sensor_driver_r503_cfg.h
 * @brief      Sensor-specific configuration for the R503 sensor driver
 *
 *             Include this header in the application when a non-default R503
 *             configuration is required. Pass a pointer to fpm_r503_cfg_t as
 *             the sensor_cfg field of fpm_cfg_t.
 *
 *             Pass NULL for sensor_cfg to use all factory defaults:
 *               - module_address:  R503_DEFAULT_ADDRESS  (0xFFFFFFFF)
 *               - module_password: R503_DEFAULT_PASSWORD (0x00000000)
 *
 * @author     Tom Christ
 * @copyright  Copyright (c) 2026 Tom Christ; MIT License
 * @date       2026-06-04
 *
 * @version    0.1  Initial Version
 */
#ifndef SENSOR_DRIVER_R503_CFG_H_
#define SENSOR_DRIVER_R503_CFG_H_

/******************************************************************************/
/*** Include files                                                            */
/******************************************************************************/
#include <stdint.h> /* uint32_t */

/******************************************************************************/
/*** Defines                                                                  */
/******************************************************************************/
/**
 * @name FPM_R503_DEFAULT_*
 * @brief Default R503 configuration values (factory settings)
 * @{
 */
/** @brief Default module address */
#define FPM_R503_DEFAULT_ADDRESS  ((uint32_t)0xFFFFFFFF)
/** @brief Default module password */
#define FPM_R503_DEFAULT_PASSWORD ((uint32_t)0x00000000)
/** @} */

/******************************************************************************/
/*** Types                                                                    */
/******************************************************************************/

/**
 * @brief R503 sensor-specific configuration
 *
 * Cast to const void * and assign to fpm_cfg_t.sensor_cfg.
 */
typedef struct
{
  uint32_t module_address;  /**< Module address; use FPM_R503_DEFAULT_ADDRESS for factory default */
  uint32_t module_password; /**< Module password; use FPM_R503_DEFAULT_PASSWORD for factory default */
} fpm_r503_cfg_t;

#endif /* SENSOR_DRIVER_R503_CFG_H_ */

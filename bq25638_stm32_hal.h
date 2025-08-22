/**
 * STM32 HAL adapter for BQ25638 I2C access
 *
 * This optional header provides a thin wrapper to create a BQ25638_I2cBus from
 * an STM32 HAL I2C handle, keeping the core driver decoupled from HAL.
 */

#ifndef BQ25638_STM32_HAL_H
#define BQ25638_STM32_HAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include "bq25638.h"

// Forward declaration to avoid hard dependency on HAL headers in the public API.
// Users including this header in STM32 projects will typically include the
// appropriate stm32xx_hal.h beforehand, which defines the same typedef.
struct __I2C_HandleTypeDef;
typedef struct __I2C_HandleTypeDef I2C_HandleTypeDef;

// Optional per-instance storage for multi-instance safety.
// If you provide one of these to the _ex function, you can create
// as many independent buses as needed without static storage.
typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint32_t timeout_ms;
} BQ25638_Stm32HalCtx;

// Create a BQ25638_I2cBus backed by STM32 HAL I2C. The returned struct holds
// the provided I2C handle via context pointer; it must remain valid.
BQ25638_I2cBus bq25638_bus_from_stm32_hal(I2C_HandleTypeDef *hi2c,
                                          uint32_t timeout_ms);

// Advanced: same as above but caller supplies storage for the context.
// This avoids static storage and is safe for multiple instances.
void bq25638_bus_from_stm32_hal_ex(I2C_HandleTypeDef *hi2c,
                                   uint32_t timeout_ms,
                                   BQ25638_Stm32HalCtx *storage,
                                   BQ25638_I2cBus *out_bus);

// Convenience: initialize a device object using STM32 HAL I2C
static inline void bq25638_init_with_stm32_hal(BQ25638_Device *device,
                                               I2C_HandleTypeDef *hi2c,
                                               uint8_t i2c_address_7bit,
                                               uint32_t timeout_ms)
{
    BQ25638_I2cBus bus = bq25638_bus_from_stm32_hal(hi2c, timeout_ms);
    bq25638_init(device, &bus, i2c_address_7bit);
}

#ifdef __cplusplus
}
#endif

#endif // BQ25638_STM32_HAL_H



#include "bq25638_stm32_hal.h"

#include <string.h>

typedef struct {
    I2C_HandleTypeDef *hi2c;
    uint32_t timeout_ms;
} BQ25638_Stm32HalCtx;

static int hal_write_reg(void *context, uint8_t dev7, uint8_t reg, const uint8_t *data, uint16_t length)
{
    if (!context || !data || length == 0) return -1;
    BQ25638_Stm32HalCtx *ctx = (BQ25638_Stm32HalCtx *)context;
    // Use HAL I2C memory write primitive which handles register address phase
    HAL_StatusTypeDef hs = HAL_I2C_Mem_Write(ctx->hi2c,
                                             (uint16_t)(dev7 << 1),
                                             reg,
                                             I2C_MEMADD_SIZE_8BIT,
                                             (uint8_t *)data,
                                             length,
                                             ctx->timeout_ms);
    return (hs == HAL_OK) ? 0 : -3;
}

static int hal_read_reg(void *context, uint8_t dev7, uint8_t reg, uint8_t *data, uint16_t length)
{
    if (!context || !data || length == 0) return -1;
    BQ25638_Stm32HalCtx *ctx = (BQ25638_Stm32HalCtx *)context;
    HAL_StatusTypeDef hs = HAL_I2C_Mem_Read(ctx->hi2c,
                                            (uint16_t)(dev7 << 1),
                                            reg,
                                            I2C_MEMADD_SIZE_8BIT,
                                            data,
                                            length,
                                            ctx->timeout_ms);
    return (hs == HAL_OK) ? 0 : -4;
}

BQ25638_I2cBus bq25638_bus_from_stm32_hal(I2C_HandleTypeDef *hi2c,
                                          uint32_t timeout_ms)
{
    static BQ25638_Stm32HalCtx ctx;
    ctx.hi2c = hi2c;
    ctx.timeout_ms = timeout_ms;
    BQ25638_I2cBus bus = {
        .write_reg = hal_write_reg,
        .read_reg = hal_read_reg,
        .context = &ctx
    };
    return bus;
}

void bq25638_bus_from_stm32_hal_ex(I2C_HandleTypeDef *hi2c,
                                   uint32_t timeout_ms,
                                   BQ25638_Stm32HalCtx *storage,
                                   BQ25638_I2cBus *out_bus)
{
    if (!storage || !out_bus) return;
    storage->hi2c = hi2c;
    storage->timeout_ms = timeout_ms;
    out_bus->write_reg = hal_write_reg;
    out_bus->read_reg = hal_read_reg;
    out_bus->context = storage;
}



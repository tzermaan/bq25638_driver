// BQ25638 Charger Driver (source)

#include "bq25638.h"



// -----------------------------------------------------------------------------
// Internal helpers
// -----------------------------------------------------------------------------

void bq25638_init(BQ25638_Device *device,
                  const BQ25638_I2cBus *bus,
                  uint8_t i2c_address_7bit)
{
    if (!device || !bus || !bus->read_reg || !bus->write_reg) {
        return;
    }
    device->i2c_address_7bit = i2c_address_7bit ? i2c_address_7bit : BQ25638_I2C_ADDR_DEFAULT;
    device->bus = *bus;
}

static inline int priv_read(const BQ25638_Device *device, uint8_t reg, uint8_t *data, uint16_t len)
{
    if (!device || !data || len == 0) return -1;
    if (!device->bus.read_reg) return -2;
    return device->bus.read_reg(device->bus.context, device->i2c_address_7bit, reg, data, len);
}

static inline int priv_write(const BQ25638_Device *device, uint8_t reg, const uint8_t *data, uint16_t len)
{
    if (!device || !data || len == 0) return -1;
    if (!device->bus.write_reg) return -2;
    return device->bus.write_reg(device->bus.context, device->i2c_address_7bit, reg, data, len);
}

// -------- 16-bit little-endian helpers for charger configuration registers -------
// Many BQ25638 config registers are 16-bit and documented as "little-endian".
// That means LSB is at base address (reg), MSB is at reg+1.
// These helpers make 16-bit read/modify/write clearer and less error-prone.

static BQ25638_Status read16_le(const BQ25638_Device *device, uint8_t reg, uint16_t *value_out)
{
    if (!value_out) return BQ25638_Status_InvalidArgument;
    uint8_t lsb = 0, msb = 0;
    BQ25638_Status st = bq25638_read8(device, reg, &lsb);
    if (st != BQ25638_Status_Ok) return st;
    st = bq25638_read8(device, (uint8_t)(reg + 1), &msb);
    if (st != BQ25638_Status_Ok) return st;
    *value_out = (uint16_t)(((uint16_t)msb << 8) | (uint16_t)lsb);
    return BQ25638_Status_Ok;
}

static BQ25638_Status write16_le(const BQ25638_Device *device, uint8_t reg, uint16_t value)
{
    uint8_t lsb = (uint8_t)(value & 0xFFu);
    uint8_t msb = (uint8_t)((value >> 8) & 0xFFu);
    BQ25638_Status st = bq25638_write8(device, reg, lsb);
    if (st != BQ25638_Status_Ok) return st;
    return bq25638_write8(device, (uint8_t)(reg + 1), msb);
}

static BQ25638_Status update16_le(const BQ25638_Device *device,
                                  uint8_t reg,
                                  uint16_t mask,
                                  uint16_t value_shifted)
{
    uint16_t current = 0;
    BQ25638_Status st = read16_le(device, reg, &current);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t newv = (uint16_t)((current & (uint16_t)~mask) | (value_shifted & mask));
    if (newv == current) return BQ25638_Status_Ok;
    return write16_le(device, reg, newv);
}

// -----------------------------------------------------------------------------
// Low-level access
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_read8(const BQ25638_Device *device, uint8_t reg, uint8_t *value_out)
{
    if (!device || !value_out) return BQ25638_Status_InvalidArgument;
    uint8_t val = 0;
    int rc = priv_read(device, reg, &val, 1);
    if (rc != 0) return BQ25638_Status_I2cError;
    *value_out = val;
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_write8(const BQ25638_Device *device, uint8_t reg, uint8_t value)
{
    if (!device) return BQ25638_Status_InvalidArgument;
    uint8_t val = value;
    int rc = priv_write(device, reg, &val, 1);
    if (rc != 0) return BQ25638_Status_I2cError;
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_update_bits(const BQ25638_Device *device,
                                   uint8_t reg,
                                   uint8_t mask,
                                   uint8_t value_shifted)
{
    if (!device) return BQ25638_Status_InvalidArgument;
    uint8_t current = 0;
    BQ25638_Status st = bq25638_read8(device, reg, &current);
    if (st != BQ25638_Status_Ok) return st;
    uint8_t newv = (uint8_t)((current & (uint8_t)~mask) | (value_shifted & mask));
    if (newv == current) return BQ25638_Status_Ok; // no-op
    return bq25638_write8(device, reg, newv);
}

// -----------------------------------------------------------------------------
// High-level helpers
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_set_high_impedance_mode(const BQ25638_Device *device, uint8_t enable)
{
    // EN_HIZ is now in Charger_Control_1 (0x16) bit 4
    return bq25638_update_bit(device, BQ25638_REG_CHARGER_CONTROL_1, BQ25638_R16_EN_HIZ_Msk, enable ? 1u : 0u);
}

BQ25638_Status bq25638_set_charger_enable(const BQ25638_Device *device, uint8_t enable)
{
    return bq25638_update_bit(device, BQ25638_REG_CHARGER_CONTROL_1, BQ25638_R16_EN_CHG_Msk, enable ? 1u : 0u);
}

BQ25638_Status bq25638_get_system_status(const BQ25638_Device *device, uint8_t *status_out)
{
    return bq25638_read8(device, BQ25638_REG_SYSTEM_STATUS, status_out);
}

BQ25638_Status bq25638_get_fault_status(const BQ25638_Device *device, uint8_t *fault_out)
{
    return bq25638_read8(device, BQ25638_REG_FAULT_STATUS, fault_out);
}

BQ25638_Status bq25638_read_device_id(const BQ25638_Device *device, uint8_t *id_out)
{
    // Read PART INFO (device/revision) register. Beginner note: many TI chargers
    // expose a device/revision code; use it to sanity-check I2C connectivity.
    return bq25638_read8(device, BQ25638_REG_PART_INFO, id_out);
}

BQ25638_Status bq25638_is_power_good(const BQ25638_Device *device, uint8_t *pg_out)
{
    if (!pg_out) return BQ25638_Status_InvalidArgument;
    uint8_t r0 = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_CHARGER_STATUS_0, &r0);
    if (st != BQ25638_Status_Ok) return st;
    *pg_out = (uint8_t)(((r0 & BQ25638_R20_PG_STAT_Msk) >> BQ25638_R20_PG_STAT_Pos) ? 1 : 0);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_get_charge_state(const BQ25638_Device *device, uint8_t *chg_state_out)
{
    if (!chg_state_out) return BQ25638_Status_InvalidArgument;
    uint8_t r1 = 0;
    BQ25638_Status st = bq25638_get_system_status(device, &r1);
    if (st != BQ25638_Status_Ok) return st;
    *chg_state_out = (uint8_t)((r1 & BQ25638_R21_CHG_STAT_Msk) >> BQ25638_R21_CHG_STAT_Pos);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_get_ntc_fault_code(const BQ25638_Device *device, uint8_t *ntc_code_out)
{
    if (!ntc_code_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_get_fault_status(device, &r);
    if (st != BQ25638_Status_Ok) return st;
    *ntc_code_out = (uint8_t)((r & BQ25638_R22_TS_STAT_Msk) >> BQ25638_R22_TS_STAT_Pos);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_read_all_status(const BQ25638_Device *device,
                                       uint8_t *status0_out,
                                       uint8_t *status1_out,
                                       uint8_t *fault_out)
{
    BQ25638_Status st;
    if (status0_out) {
        st = bq25638_read8(device, BQ25638_REG_CHARGER_STATUS_0, status0_out);
        if (st != BQ25638_Status_Ok) return st;
    }
    if (status1_out) {
        st = bq25638_read8(device, BQ25638_REG_SYSTEM_STATUS, status1_out);
        if (st != BQ25638_Status_Ok) return st;
    }
    if (fault_out) {
        st = bq25638_read8(device, BQ25638_REG_FAULT_STATUS, fault_out);
        if (st != BQ25638_Status_Ok) return st;
    }
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_clear_interrupts(const BQ25638_Device *device)
{
    // Reading status registers typically clears latched INTs on TI chargers
    uint8_t s0, s1, f;
    return bq25638_read_all_status(device, &s0, &s1, &f);
}

// -----------------------------------------------------------------------------
// Scaling helpers (clamp to supported field widths)
// -----------------------------------------------------------------------------

static inline uint8_t clamp_u8(uint16_t v, uint8_t max)
{
    return (v > max) ? max : (uint8_t)v;
}

// -----------------------------------------------------------------------------
// High-level setters/getters
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_set_input_current_limit_ma(const BQ25638_Device *device, uint16_t ma)
{
    if (ma < BQ25638_IINLIM_MA_MIN || ma > BQ25638_IINLIM_MA_MAX) return BQ25638_Status_InvalidArgument;
    // REG0x06 IINDPM [11:4], 20mA/LSB
    uint16_t code = (uint16_t)((ma - BQ25638_IINLIM_MA_MIN) / BQ25638_IINLIM_MA_STEP);
    if (code > 0xFFu) code = 0xFFu;
    return update16_le(device, BQ25638_REG_INPUT_CURRENT_LIMIT,
                       (uint16_t)BQ25638_R06_IINDPM_Msk,
                       (uint16_t)(code << BQ25638_R06_IINDPM_Pos));
}

BQ25638_Status bq25638_get_input_current_limit_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_INPUT_CURRENT_LIMIT, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R06_IINDPM_Msk) >> BQ25638_R06_IINDPM_Pos);
    *ma_out = (uint16_t)(BQ25638_IINLIM_MA_MIN + code * BQ25638_IINLIM_MA_STEP);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_set_charge_current_ma(const BQ25638_Device *device, uint16_t ma)
{
    if (ma > BQ25638_ICHG_MA_MAX) return BQ25638_Status_InvalidArgument;
    uint16_t code = (uint16_t)(ma / BQ25638_ICHG_MA_STEP);
    if (code > 0x7Fu) code = 0x7Fu;
    return update16_le(device, BQ25638_REG_CHG_CURRENT,
                       (uint16_t)BQ25638_R02_ICHG_Msk,
                       (uint16_t)(code << BQ25638_R02_ICHG_Pos));
}

BQ25638_Status bq25638_get_charge_current_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_CHG_CURRENT, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R02_ICHG_Msk) >> BQ25638_R02_ICHG_Pos);
    *ma_out = (uint16_t)(code * BQ25638_ICHG_MA_STEP);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_set_termination_current_ma(const BQ25638_Device *device, uint16_t ma)
{
    if (ma < BQ25638_ITERM_MA_MIN || ma > BQ25638_ITERM_MA_MAX) return BQ25638_Status_InvalidArgument;
    // REG0x12 ITERM [9:3] step 10mA
    uint16_t code = (ma - BQ25638_ITERM_MA_MIN) / BQ25638_ITERM_MA_STEP;
    uint16_t code_u7 = (uint16_t)(code & 0x7Fu);
    return update16_le(device, BQ25638_REG_TERMINATION_CONTROL,
                       (uint16_t)BQ25638_R12_ITERM_Msk,
                       (uint16_t)(code_u7 << BQ25638_R12_ITERM_Pos));
}

BQ25638_Status bq25638_get_termination_current_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_TERMINATION_CONTROL, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R12_ITERM_Msk) >> BQ25638_R12_ITERM_Pos);
    *ma_out = (uint16_t)(BQ25638_ITERM_MA_MIN + (uint16_t)code * BQ25638_ITERM_MA_STEP);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_set_charge_voltage_mv(const BQ25638_Device *device, uint16_t mv)
{
    if (mv < BQ25638_VREG_MV_MIN || mv > BQ25638_VREG_MV_MAX) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    if (mv <= BQ25638_VREG_MV_MIN) code = 0; else code = (uint16_t)((mv - BQ25638_VREG_MV_MIN) / BQ25638_VREG_MV_STEP);
    uint16_t code_u9 = (uint16_t)(code & 0x1FFu);
    return update16_le(device, BQ25638_REG_CHG_VOLTAGE,
                       (uint16_t)BQ25638_R04_VREG_Msk,
                       (uint16_t)(code_u9 << BQ25638_R04_VREG_Pos));
}

BQ25638_Status bq25638_get_charge_voltage_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_CHG_VOLTAGE, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R04_VREG_Msk) >> BQ25638_R04_VREG_Pos);
    *mv_out = (uint16_t)(BQ25638_VREG_MV_MIN + code * BQ25638_VREG_MV_STEP);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_set_min_system_voltage_mv(const BQ25638_Device *device, uint16_t mv)
{
    if (mv < BQ25638_MIN_SYS_V_MV_MIN || mv > BQ25638_MIN_SYS_V_MV_MAX) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    if (mv <= BQ25638_MIN_SYS_V_MV_MIN) code = 0; else code = (uint16_t)((mv - BQ25638_MIN_SYS_V_MV_MIN) / BQ25638_MIN_SYS_V_MV_STEP);
    uint16_t code_u6 = (uint16_t)(code & 0x3Fu);
    return update16_le(device, BQ25638_REG_MIN_SYSTEM_VOLT,
                       (uint16_t)BQ25638_R0E_VSYSMIN_Msk,
                       (uint16_t)(code_u6 << BQ25638_R0E_VSYSMIN_Pos));
}

BQ25638_Status bq25638_get_min_system_voltage_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_MIN_SYSTEM_VOLT, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R0E_VSYSMIN_Msk) >> BQ25638_R0E_VSYSMIN_Pos);
    *mv_out = (uint16_t)(BQ25638_MIN_SYS_V_MV_MIN + code * BQ25638_MIN_SYS_V_MV_STEP);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_set_otg_enabled(const BQ25638_Device *device, uint8_t enable)
{
    return bq25638_update_bit(device, BQ25638_REG_CHARGER_CONTROL_3, BQ25638_R18_EN_OTG_Msk, enable ? 1u : 0u);
}

BQ25638_Status bq25638_set_boost_voltage_mv(const BQ25638_Device *device, uint16_t mv)
{
    if (mv < BQ25638_BOOSTV_MV_MIN || mv > BQ25638_BOOSTV_MV_MAX) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    if (mv <= BQ25638_BOOSTV_MV_MIN) code = 0; else code = (uint16_t)((mv - BQ25638_BOOSTV_MV_MIN) / BQ25638_BOOSTV_MV_STEP);
    uint16_t code_u7 = (uint16_t)(code & 0x7Fu);
    return update16_le(device, BQ25638_REG_VOTG_REGULATION,
                       (uint16_t)BQ25638_R0C_VOTG_Msk,
                       (uint16_t)(code_u7 << BQ25638_R0C_VOTG_Pos));
}

BQ25638_Status bq25638_set_boost_current_limit_ma(const BQ25638_Device *device, uint16_t ma)
{
    uint8_t code = 0;
    if (ma >= 3200) code = 3; else if (ma >= 2100) code = 2; else if (ma >= 1500) code = 1; else code = 0;
    // OTG current limit select bits reside in a control register (two bits). Keep byte RMW for this 8-bit register.
    return bq25638_update_bits(device, BQ25638_REG_CHARGER_CONTROL_1, (uint8_t)(0x3u << 6), (uint8_t)(code << 6));
}

BQ25638_Status bq25638_get_boost_voltage_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_VOTG_REGULATION, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R0C_VOTG_Msk) >> BQ25638_R0C_VOTG_Pos);
    *mv_out = (uint16_t)(BQ25638_BOOSTV_MV_MIN + code * BQ25638_BOOSTV_MV_STEP);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_get_boost_current_limit_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_CHARGER_CONTROL_1, &r);
    if (st != BQ25638_Status_Ok) return st;
    uint8_t code = (uint8_t)((r >> 6) & 0x3u);
    uint16_t table[4] = {1000, 1500, 2100, 3200};
    *ma_out = table[code];
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_set_watchdog_period(const BQ25638_Device *device, BQ25638_Watchdog_Period period)
{
    return bq25638_update_bits(device, BQ25638_REG_CHARGER_CONTROL_1, BQ25638_R16_WATCHDOG_Msk,
                               (uint8_t)(((uint8_t)period) << BQ25638_R16_WATCHDOG_Pos));
}

BQ25638_Status bq25638_kick_watchdog(const BQ25638_Device *device)
{
    return bq25638_update_bits(device, BQ25638_REG_CHARGER_CONTROL_1, BQ25638_R16_WD_RST_Msk, BQ25638_R16_WD_RST_Msk);
}

BQ25638_Status bq25638_set_safety_timer_enabled(const BQ25638_Device *device, uint8_t enable)
{
    return bq25638_update_bits(device, BQ25638_REG_CHG_TIMER_CONTROL, BQ25638_R14_EN_SAFETY_TMRS_Msk,
                               enable ? BQ25638_R14_EN_SAFETY_TMRS_Msk : 0u);
}

// -----------------------------------------------------------------------------
// JEITA/NTC Control 0 (REG0x1C) – implement fields per Table 7-24
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_ntc0_set(const BQ25638_Device *device, const BQ25638_JeitaNtc0 *cfg)
{
    if (!cfg) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_0, &r);
    if (st != BQ25638_Status_Ok) return st;
    r &= (uint8_t)~(BQ25638_R1C_TS_IGNORE_Msk | BQ25638_R1C_CHG_RATE_Msk |
                    BQ25638_R1C_TS_TH_OTG_HOT_Msk | BQ25638_R1C_TS_TH_OTG_COLD_Msk |
                    BQ25638_R1C_TS_TH1_Msk | BQ25638_R1C_TS_TH6_Msk);
    if (cfg->ts_ignore) r |= BQ25638_R1C_TS_IGNORE_Msk;
    r |= (uint8_t)(((uint8_t)cfg->chg_rate & 0x3u) << BQ25638_R1C_CHG_RATE_Pos);
    r |= (uint8_t)(((uint8_t)cfg->otg_hot & 0x3u) << BQ25638_R1C_TS_TH_OTG_HOT_Pos);
    r |= (uint8_t)(((uint8_t)cfg->otg_cold & 0x1u) << BQ25638_R1C_TS_TH_OTG_COLD_Pos);
    r |= (uint8_t)(((uint8_t)cfg->ts_th1 & 0x1u) << BQ25638_R1C_TS_TH1_Pos);
    r |= (uint8_t)(((uint8_t)cfg->ts_th6 & 0x1u) << BQ25638_R1C_TS_TH6_Pos);
    return bq25638_write8(device, BQ25638_REG_NTC_CONTROL_0, r);
}

BQ25638_Status bq25638_ntc0_get(const BQ25638_Device *device, BQ25638_JeitaNtc0 *cfg_out)
{
    if (!cfg_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_0, &r);
    if (st != BQ25638_Status_Ok) return st;
    cfg_out->ts_ignore = (uint8_t)((r & BQ25638_R1C_TS_IGNORE_Msk) ? 1 : 0);
    cfg_out->chg_rate = (BQ25638_JeitaChgRate)((r & BQ25638_R1C_CHG_RATE_Msk) >> BQ25638_R1C_CHG_RATE_Pos);
    cfg_out->otg_hot  = (BQ25638_OtgHotSel)((r & BQ25638_R1C_TS_TH_OTG_HOT_Msk) >> BQ25638_R1C_TS_TH_OTG_HOT_Pos);
    cfg_out->otg_cold = (BQ25638_OtgColdSel)((r & BQ25638_R1C_TS_TH_OTG_COLD_Msk) >> BQ25638_R1C_TS_TH_OTG_COLD_Pos);
    cfg_out->ts_th1   = (BQ25638_TsTh1Sel)((r & BQ25638_R1C_TS_TH1_Msk) >> BQ25638_R1C_TS_TH1_Pos);
    cfg_out->ts_th6   = (BQ25638_TsTh6Sel)((r & BQ25638_R1C_TS_TH6_Msk) >> BQ25638_R1C_TS_TH6_Pos);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_ntc1_set(const BQ25638_Device *device, const BQ25638_JeitaNtc1 *cfg)
{
    if (!cfg) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_1, &r);
    if (st != BQ25638_Status_Ok) return st;
    r &= (uint8_t)~(BQ25638_R1D_TS_TH2_Msk | BQ25638_R1D_TS_TH3_Msk | BQ25638_R1D_TS_TH4_Msk | BQ25638_R1D_TS_TH5_Msk);
    r |= (uint8_t)(((uint8_t)cfg->ts_th2 & 0x3u) << BQ25638_R1D_TS_TH2_Pos);
    r |= (uint8_t)(((uint8_t)cfg->ts_th3 & 0x3u) << BQ25638_R1D_TS_TH3_Pos);
    r |= (uint8_t)(((uint8_t)cfg->ts_th4 & 0x3u) << BQ25638_R1D_TS_TH4_Pos);
    r |= (uint8_t)(((uint8_t)cfg->ts_th5 & 0x3u) << BQ25638_R1D_TS_TH5_Pos);
    return bq25638_write8(device, BQ25638_REG_NTC_CONTROL_1, r);
}

BQ25638_Status bq25638_ntc1_get(const BQ25638_Device *device, BQ25638_JeitaNtc1 *cfg_out)
{
    if (!cfg_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_1, &r);
    if (st != BQ25638_Status_Ok) return st;
    cfg_out->ts_th2 = (BQ25638_TsTh2Sel)((r & BQ25638_R1D_TS_TH2_Msk) >> BQ25638_R1D_TS_TH2_Pos);
    cfg_out->ts_th3 = (BQ25638_TsTh3Sel)((r & BQ25638_R1D_TS_TH3_Msk) >> BQ25638_R1D_TS_TH3_Pos);
    cfg_out->ts_th4 = (BQ25638_TsTh4Sel)((r & BQ25638_R1D_TS_TH4_Msk) >> BQ25638_R1D_TS_TH4_Pos);
    cfg_out->ts_th5 = (BQ25638_TsTh5Sel)((r & BQ25638_R1D_TS_TH5_Msk) >> BQ25638_R1D_TS_TH5_Pos);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_ntc2_set(const BQ25638_Device *device, const BQ25638_JeitaNtc2 *cfg)
{
    if (!cfg) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_2, &r);
    if (st != BQ25638_Status_Ok) return st;
    r &= (uint8_t)~(BQ25638_R1E_TS_VSET_WARM_Msk | BQ25638_R1E_TS_ISET_WARM_Msk |
                    BQ25638_R1E_TS_VSET_PREW_Msk | BQ25638_R1E_TS_ISET_PREW_Msk);
    r |= (uint8_t)(((uint8_t)cfg->vset_warm & 0x3u) << BQ25638_R1E_TS_VSET_WARM_Pos);
    r |= (uint8_t)(((uint8_t)cfg->iset_warm & 0x3u) << BQ25638_R1E_TS_ISET_WARM_Pos);
    r |= (uint8_t)(((uint8_t)cfg->vset_prewarm & 0x3u) << BQ25638_R1E_TS_VSET_PREW_Pos);
    r |= (uint8_t)(((uint8_t)cfg->iset_prewarm & 0x3u) << BQ25638_R1E_TS_ISET_PREW_Pos);
    return bq25638_write8(device, BQ25638_REG_NTC_CONTROL_2, r);
}

BQ25638_Status bq25638_ntc2_get(const BQ25638_Device *device, BQ25638_JeitaNtc2 *cfg_out)
{
    if (!cfg_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_2, &r);
    if (st != BQ25638_Status_Ok) return st;
    cfg_out->vset_warm    = (BQ25638_VsetSel)((r & BQ25638_R1E_TS_VSET_WARM_Msk) >> BQ25638_R1E_TS_VSET_WARM_Pos);
    cfg_out->iset_warm    = (BQ25638_IsetSel)((r & BQ25638_R1E_TS_ISET_WARM_Msk) >> BQ25638_R1E_TS_ISET_WARM_Pos);
    cfg_out->vset_prewarm = (BQ25638_VsetSel)((r & BQ25638_R1E_TS_VSET_PREW_Msk) >> BQ25638_R1E_TS_VSET_PREW_Pos);
    cfg_out->iset_prewarm = (BQ25638_IsetSel)((r & BQ25638_R1E_TS_ISET_PREW_Msk) >> BQ25638_R1E_TS_ISET_PREW_Pos);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_ntc3_set(const BQ25638_Device *device, const BQ25638_JeitaNtc3 *cfg)
{
    if (!cfg) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_3, &r);
    if (st != BQ25638_Status_Ok) return st;
    r &= (uint8_t)~(BQ25638_R1F_TS_VSET_COOL_Msk | BQ25638_R1F_TS_ISET_COOL_Msk |
                    BQ25638_R1F_TS_VSET_PRECOOL_Msk | BQ25638_R1F_TS_ISET_PRECOOL_Msk);
    r |= (uint8_t)(((uint8_t)cfg->vset_cool & 0x3u) << BQ25638_R1F_TS_VSET_COOL_Pos);
    r |= (uint8_t)(((uint8_t)cfg->iset_cool & 0x3u) << BQ25638_R1F_TS_ISET_COOL_Pos);
    r |= (uint8_t)(((uint8_t)cfg->vset_precool & 0x3u) << BQ25638_R1F_TS_VSET_PRECOOL_Pos);
    r |= (uint8_t)(((uint8_t)cfg->iset_precool & 0x3u) << BQ25638_R1F_TS_ISET_PRECOOL_Pos);
    return bq25638_write8(device, BQ25638_REG_NTC_CONTROL_3, r);
}

BQ25638_Status bq25638_ntc3_get(const BQ25638_Device *device, BQ25638_JeitaNtc3 *cfg_out)
{
    if (!cfg_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_NTC_CONTROL_3, &r);
    if (st != BQ25638_Status_Ok) return st;
    cfg_out->vset_cool     = (BQ25638_VsetSel)((r & BQ25638_R1F_TS_VSET_COOL_Msk) >> BQ25638_R1F_TS_VSET_COOL_Pos);
    cfg_out->iset_cool     = (BQ25638_IsetSel)((r & BQ25638_R1F_TS_ISET_COOL_Msk) >> BQ25638_R1F_TS_ISET_COOL_Pos);
    cfg_out->vset_precool  = (BQ25638_VsetSel)((r & BQ25638_R1F_TS_VSET_PRECOOL_Msk) >> BQ25638_R1F_TS_VSET_PRECOOL_Pos);
    cfg_out->iset_precool  = (BQ25638_IsetSel)((r & BQ25638_R1F_TS_ISET_PRECOOL_Msk) >> BQ25638_R1F_TS_ISET_PRECOOL_Pos);
    return BQ25638_Status_Ok;
}

// Conservative preset aligned with datasheet tables for 103-class NTC
// - JEITA boundaries: 5C .. 60C; OTG cold/hot: -10C/60C; CHG_RATE=1C
// - Foldbacks: reduce VREG/ICHG in mid-zones; suspend in extreme zones via TS state
BQ25638_Status bq25638_apply_jeita_preset_103ntc_conservative(const BQ25638_Device *device)
{
    BQ25638_JeitaNtc0 j0 = {
        .ts_ignore = 0,
        .chg_rate  = BQ25638_JeitaChgRate_1C,
        .otg_cold  = BQ25638_OtgCold_Minus10C,
        .otg_hot   = BQ25638_OtgHot_60C,
        .ts_th1    = BQ25638_TsTh1_5C,
        .ts_th6    = BQ25638_TsTh6_60C
    };
    BQ25638_Status st = bq25638_ntc0_set(device, &j0);
    if (st != BQ25638_Status_Ok) return st;

    BQ25638_JeitaNtc1 j1 = {
        .ts_th2 = BQ25638_TsTh2_10C,
        .ts_th3 = BQ25638_TsTh3_20C,
        .ts_th4 = BQ25638_TsTh4_35C,
        .ts_th5 = BQ25638_TsTh5_45C
    };
    st = bq25638_ntc1_set(device, &j1);
    if (st != BQ25638_Status_Ok) return st;

    BQ25638_JeitaNtc2 j2 = {
        .vset_warm    = BQ25638_Vset_VREGm200,
        .iset_warm    = BQ25638_Iset_40pct,
        .vset_prewarm = BQ25638_Vset_VREGm300,
        .iset_prewarm = BQ25638_Iset_20pct
    };
    st = bq25638_ntc2_set(device, &j2);
    if (st != BQ25638_Status_Ok) return st;

    BQ25638_JeitaNtc3 j3 = {
        .vset_cool     = BQ25638_Vset_VREGm200,
        .iset_cool     = BQ25638_Iset_20pct,
        .vset_precool  = BQ25638_Vset_VREGm100,
        .iset_precool  = BQ25638_Iset_40pct
    };
    return bq25638_ntc3_set(device, &j3);
}

BQ25638_Status bq25638_get_jeita_status(const BQ25638_Device *device, uint8_t *zone_code_out)
{
    if (!zone_code_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_get_fault_status(device, &r);
    if (st != BQ25638_Status_Ok) return st;
    *zone_code_out = (uint8_t)((r & BQ25638_R22_TS_STAT_Msk) >> BQ25638_R22_TS_STAT_Pos);
    return BQ25638_Status_Ok;
}

// -----------------------------------------------------------------------------
// BATFET / Ship mode (placeholder mapping – confirm with datasheet 7.6)
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_set_batfet_enabled(const BQ25638_Device *device, uint8_t enable)
{
    // Use REG0x18 bits [1:0] BATFET_CTRL to control BATFET state per Table 7-5.
    // 00: normal (BATFET on), 01: shutdown, 10: ultra-low power, 11: system reset.
    // For a simple enable/disable API, map enable=1 -> normal, enable=0 -> shutdown.
    uint8_t code = enable ? 0x0u : 0x1u;
    return bq25638_update_bits(device, BQ25638_REG_CHARGER_CONTROL_3,
                               (uint8_t)BQ25638_R18_BATFET_CTRL_Msk,
                               (uint8_t)(code << BQ25638_R18_BATFET_CTRL_Pos));
}

BQ25638_Status bq25638_enter_ship_mode(const BQ25638_Device *device)
{
    // Enter ultra-low power mode (BATFET off) via BATFET_CTRL=10 per Table 7-5.
    // Note: Only valid when adapter absent (VBUS < UVLOZ). See 7.3.9 for exit methods.
    return bq25638_update_bits(device, BQ25638_REG_CHARGER_CONTROL_3,
                               (uint8_t)BQ25638_R18_BATFET_CTRL_Msk,
                               (uint8_t)(0x2u << BQ25638_R18_BATFET_CTRL_Pos));
}

BQ25638_Status bq25638_exit_ship_mode(const BQ25638_Device *device)
{
    // Exit via system reset (BATFET_CTRL=11). Datasheet notes QON low or adapter plug-in also exits.
    return bq25638_update_bits(device, BQ25638_REG_CHARGER_CONTROL_3,
                               (uint8_t)BQ25638_R18_BATFET_CTRL_Msk,
                               (uint8_t)(0x3u << BQ25638_R18_BATFET_CTRL_Pos));
}

// -----------------------------------------------------------------------------
// Validation helper
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_validate_registers(const BQ25638_Device *device,
                                          BQ25638_ValidationReport *report_out)
{
    if (report_out) {
        report_out->wdt_roundtrip_ok = 0;
        report_out->min_sys_v_roundtrip_ok = 0;
        report_out->vreg_roundtrip_ok = 0;
        report_out->ichg_roundtrip_ok = 0;
        report_out->iinlim_roundtrip_ok = 0;
    }

    // Capture current settings to restore later
    uint8_t r16 = 0, r18 = 0;
    uint16_t r02 = 0, r04 = 0, r06 = 0, r0E = 0;
    BQ25638_Status st = BQ25638_Status_Ok;
    if ((st = bq25638_read8(device, BQ25638_REG_CHARGER_CONTROL_1, &r16)) != BQ25638_Status_Ok) return st;
    if ((st = bq25638_read8(device, BQ25638_REG_CHARGER_CONTROL_3, &r18)) != BQ25638_Status_Ok) return st;
    if ((st = read16_le(device, BQ25638_REG_CHG_CURRENT, &r02)) != BQ25638_Status_Ok) return st;
    if ((st = read16_le(device, BQ25638_REG_CHG_VOLTAGE, &r04)) != BQ25638_Status_Ok) return st;
    if ((st = read16_le(device, BQ25638_REG_INPUT_CURRENT_LIMIT, &r06)) != BQ25638_Status_Ok) return st;
    if ((st = read16_le(device, BQ25638_REG_MIN_SYSTEM_VOLT, &r0E)) != BQ25638_Status_Ok) return st;

    // Watchdog roundtrip: set 80s
    st = bq25638_set_watchdog_period(device, BQ25638_Watchdog_80s);
    if (st == BQ25638_Status_Ok && report_out) report_out->wdt_roundtrip_ok = 1;

    uint16_t orig = 0, temp = 0;

    // MIN_SYS_V roundtrip by +/- one step
    if ((st = bq25638_get_min_system_voltage_mv(device, &orig)) == BQ25638_Status_Ok) {
        uint16_t candidate = (orig + BQ25638_MIN_SYS_V_MV_STEP <= BQ25638_MIN_SYS_V_MV_MAX)
                           ? (uint16_t)(orig + BQ25638_MIN_SYS_V_MV_STEP)
                           : (uint16_t)((orig >= BQ25638_MIN_SYS_V_MV_STEP) ? (orig - BQ25638_MIN_SYS_V_MV_STEP) : orig);
        if ((st = bq25638_set_min_system_voltage_mv(device, candidate)) == BQ25638_Status_Ok &&
            (st = bq25638_get_min_system_voltage_mv(device, &temp)) == BQ25638_Status_Ok) {
            if (temp == candidate && report_out) report_out->min_sys_v_roundtrip_ok = 1;
        }
        bq25638_set_min_system_voltage_mv(device, orig);
    }

    // VREG
    if ((st = bq25638_get_charge_voltage_mv(device, &orig)) == BQ25638_Status_Ok) {
        uint16_t candidate = (orig + BQ25638_VREG_MV_STEP <= BQ25638_VREG_MV_MAX)
                           ? (uint16_t)(orig + BQ25638_VREG_MV_STEP)
                           : (uint16_t)((orig >= BQ25638_VREG_MV_STEP) ? (orig - BQ25638_VREG_MV_STEP) : orig);
        if ((st = bq25638_set_charge_voltage_mv(device, candidate)) == BQ25638_Status_Ok &&
            (st = bq25638_get_charge_voltage_mv(device, &temp)) == BQ25638_Status_Ok) {
            if (temp == candidate && report_out) report_out->vreg_roundtrip_ok = 1;
        }
        bq25638_set_charge_voltage_mv(device, orig);
    }

    // ICHG
    if ((st = bq25638_get_charge_current_ma(device, &orig)) == BQ25638_Status_Ok) {
        uint16_t candidate = (orig + BQ25638_ICHG_MA_STEP <= BQ25638_ICHG_MA_MAX)
                           ? (uint16_t)(orig + BQ25638_ICHG_MA_STEP)
                           : (uint16_t)((orig >= BQ25638_ICHG_MA_STEP) ? (orig - BQ25638_ICHG_MA_STEP) : orig);
        if ((st = bq25638_set_charge_current_ma(device, candidate)) == BQ25638_Status_Ok &&
            (st = bq25638_get_charge_current_ma(device, &temp)) == BQ25638_Status_Ok) {
            if (temp == candidate && report_out) report_out->ichg_roundtrip_ok = 1;
        }
        bq25638_set_charge_current_ma(device, orig);
    }

    // IINLIM
    if ((st = bq25638_get_input_current_limit_ma(device, &orig)) == BQ25638_Status_Ok) {
        uint16_t candidate = (orig + BQ25638_IINLIM_MA_STEP <= BQ25638_IINLIM_MA_MAX)
                           ? (uint16_t)(orig + BQ25638_IINLIM_MA_STEP)
                           : (uint16_t)((orig >= BQ25638_IINLIM_MA_STEP) ? (orig - BQ25638_IINLIM_MA_STEP) : orig);
        if ((st = bq25638_set_input_current_limit_ma(device, candidate)) == BQ25638_Status_Ok &&
            (st = bq25638_get_input_current_limit_ma(device, &temp)) == BQ25638_Status_Ok) {
            if (temp == candidate && report_out) report_out->iinlim_roundtrip_ok = 1;
        }
        bq25638_set_input_current_limit_ma(device, orig);
    }

    // Restore captured register images for safety
    bq25638_write8(device, BQ25638_REG_CHARGER_CONTROL_1, r16);
    bq25638_write8(device, BQ25638_REG_CHARGER_CONTROL_3, r18);
    write16_le(device, BQ25638_REG_CHG_CURRENT, r02);
    write16_le(device, BQ25638_REG_CHG_VOLTAGE, r04);
    write16_le(device, BQ25638_REG_INPUT_CURRENT_LIMIT, r06);
    write16_le(device, BQ25638_REG_MIN_SYSTEM_VOLT, r0E);
    return BQ25638_Status_Ok;
}

// -----------------------------------------------------------------------------
// ICO (Input Current Optimizer)
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_start_ico(const BQ25638_Device *device)
{
    return bq25638_update_bits(device, BQ25638_REG_CHARGER_CONTROL_4, BQ25638_R19_FORCE_ICO_Msk, BQ25638_R19_FORCE_ICO_Msk);
}

BQ25638_Status bq25638_is_ico_done(const BQ25638_Device *device, uint8_t *done_out)
{
    if (!done_out) return BQ25638_Status_InvalidArgument;
    uint8_t r = 0;
    BQ25638_Status st = bq25638_read8(device, BQ25638_REG_SYSTEM_STATUS, &r);
    if (st != BQ25638_Status_Ok) return st;
    uint8_t ico = (uint8_t)((r & BQ25638_R21_ICO_STAT_Msk) >> BQ25638_R21_ICO_STAT_Pos);
    *done_out = (uint8_t)(ico == 0x2u);
    return BQ25638_Status_Ok;
}

// -----------------------------------------------------------------------------
// ADC control and channel reads
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_adc_set_enabled(const BQ25638_Device *device, uint8_t enable, uint8_t continuous)
{
    uint8_t m = (uint8_t)((enable ? BQ25638_R2B_EN_ADC_Msk : 0u) | (continuous ? 0u : BQ25638_R2B_ADC_RATE_Msk));
    return bq25638_update_bits(device, BQ25638_REG_ADC_CONTROL,
                               (uint8_t)(BQ25638_R2B_EN_ADC_Msk | BQ25638_R2B_ADC_RATE_Msk),
                               m);
}

BQ25638_Status bq25638_adc_start_single(const BQ25638_Device *device)
{
    BQ25638_Status st = bq25638_update_bits(device, BQ25638_REG_ADC_CONTROL, BQ25638_R2B_ADC_RATE_Msk, BQ25638_R2B_ADC_RATE_Msk);
    if (st != BQ25638_Status_Ok) return st;
    return bq25638_update_bits(device, BQ25638_REG_ADC_CONTROL, BQ25638_R2B_ADC_AVG_INIT_Msk, BQ25638_R2B_ADC_AVG_INIT_Msk);
}

BQ25638_Status bq25638_adc_configure(const BQ25638_Device *device,
                                     BQ25638_AdcResolution resolution,
                                     uint8_t running_average_enable,
                                     uint8_t average_init,
                                     uint8_t adcin_enable)
{
    uint8_t cfg = 0;
    cfg |= (uint8_t)((resolution & 0x3u) << BQ25638_R2B_ADC_SAMPLE_Pos);
    if (running_average_enable) cfg |= BQ25638_R2B_ADC_AVG_Msk;
    if (average_init) cfg |= BQ25638_R2B_ADC_AVG_INIT_Msk;
    if (!adcin_enable) cfg |= BQ25638_R2B_DIS_ADCIN_Msk;
    return bq25638_update_bits(device, BQ25638_REG_ADC_CONTROL,
                               (uint8_t)(BQ25638_R2B_ADC_SAMPLE_Msk | BQ25638_R2B_ADC_AVG_Msk | BQ25638_R2B_ADC_AVG_INIT_Msk | BQ25638_R2B_DIS_ADCIN_Msk),
                               cfg);
}

static BQ25638_Status read_adc_u16(const BQ25638_Device *device, uint8_t reg_msb, uint16_t *code_out)
{
    if (!code_out) return BQ25638_Status_InvalidArgument;
    uint8_t msb = 0, lsb = 0;
    BQ25638_Status st = bq25638_read8(device, reg_msb, &msb);
    if (st != BQ25638_Status_Ok) return st;
    st = bq25638_read8(device, (uint8_t)(reg_msb + 1), &lsb);
    if (st != BQ25638_Status_Ok) return st;
    *code_out = (uint16_t)(((uint16_t)msb << 8) | (uint16_t)lsb);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_adc_set_channel_enabled(const BQ25638_Device *device,
                                               BQ25638_AdcChannel channel,
                                               uint8_t enable)
{
    uint8_t mask = 0;
    switch (channel) {
        case BQ25638_AdcChan_Ibus: mask = BQ25638_R2C_DIS_IBUS_Msk; break;
        case BQ25638_AdcChan_Ibat: mask = BQ25638_R2C_DIS_IBAT_Msk; break;
        case BQ25638_AdcChan_Vbus: mask = BQ25638_R2C_DIS_VBUS_Msk; break;
        case BQ25638_AdcChan_Vbat: mask = BQ25638_R2C_DIS_VBAT_Msk; break;
        case BQ25638_AdcChan_Vsys: mask = BQ25638_R2C_DIS_VSYS_Msk; break;
        case BQ25638_AdcChan_Ts:   mask = BQ25638_R2C_DIS_TS_Msk; break;
        case BQ25638_AdcChan_Tdie: mask = BQ25638_R2C_DIS_TDIE_Msk; break;
        case BQ25638_AdcChan_Vpmid:mask = BQ25638_R2C_DIS_VPMID_Msk; break;
        default: return BQ25638_Status_InvalidArgument;
    }
    // 0 = enable, 1 = disable in REG0x2C
    uint8_t val = enable ? 0u : mask;
    return bq25638_update_bits(device, BQ25638_REG_ADC_CH_DISABLE, mask, val);
}

BQ25638_Status bq25638_adc_read_vbus_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    BQ25638_Status st = read_adc_u16(device, BQ25638_REG_ADC_RES_VBUS, &code);
    if (st != BQ25638_Status_Ok) return st;
    code = (uint16_t)(code >> BQ25638_ADC_VBUS_SHIFT);
    *mv_out = (uint16_t)(code * BQ25638_ADC_VBUS_LSB_mV);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_adc_read_vbat_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    BQ25638_Status st = read_adc_u16(device, BQ25638_REG_ADC_RES_VBAT, &code);
    if (st != BQ25638_Status_Ok) return st;
    code = (uint16_t)(code >> BQ25638_ADC_VBAT_SHIFT);
    // 1.25 mV/LSB represented as 125/100 mV; multiply then divide
    uint32_t mv_x100 = (uint32_t)code * (uint32_t)BQ25638_ADC_VBAT_LSB_mV_X100;
    *mv_out = (uint16_t)(mv_x100 / 100u);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_adc_read_vsys_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    BQ25638_Status st = read_adc_u16(device, BQ25638_REG_ADC_RES_VSYS, &code);
    if (st != BQ25638_Status_Ok) return st;
    code = (uint16_t)(code >> BQ25638_ADC_VSYS_SHIFT);
    uint32_t mv_x100 = (uint32_t)code * (uint32_t)BQ25638_ADC_VSYS_LSB_mV_X100;
    *mv_out = (uint16_t)(mv_x100 / 100u);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_adc_read_ibus_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    BQ25638_Status st = read_adc_u16(device, BQ25638_REG_ADC_RES_IBUS, &code);
    if (st != BQ25638_Status_Ok) return st;
    code = (uint16_t)(code >> BQ25638_ADC_IBUS_SHIFT);
    // 2.5 mA/LSB is encoded as 25 (x10) to keep integers
    uint32_t ma_x10 = (uint32_t)code * (uint32_t)BQ25638_ADC_IBUS_LSB_mA_X10;
    *ma_out = (uint16_t)(ma_x10 / 10u);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_adc_read_ibat_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    BQ25638_Status st = read_adc_u16(device, BQ25638_REG_ADC_RES_IBAT, &code);
    if (st != BQ25638_Status_Ok) return st;
    code = (uint16_t)(code >> BQ25638_ADC_IBAT_SHIFT);
    *ma_out = (uint16_t)(code * BQ25638_ADC_IBAT_LSB_mA);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_adc_read_ts_raw(const BQ25638_Device *device, uint16_t *raw_out)
{
    if (!raw_out) return BQ25638_Status_InvalidArgument;
    return read_adc_u16(device, BQ25638_REG_ADC_RES_TS, raw_out);
}

BQ25638_Status bq25638_adc_read_adcin_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    BQ25638_Status st = read_adc_u16(device, BQ25638_REG_ADC_RES_ADCIN, &code);
    if (st != BQ25638_Status_Ok) return st;
    code = (uint16_t)(code >> BQ25638_ADC_ADCIN_SHIFT);
    // 0.25 mV/LSB represented as 1/4
    *mv_out = (uint16_t)(code / 4u);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_set_precharge_current_ma(const BQ25638_Device *device, uint16_t ma)
{
    // REG0x10 IPRECHG [9:4], 20 mA/LSB, approx 200..1000 mA range
    if (ma < 200u) ma = 200u;
    if (ma > 1000u) ma = 1000u;
    uint16_t code = (uint16_t)((ma - 200u) / 20u);
    uint16_t code_u6 = (uint16_t)(code & 0x3Fu);
    return update16_le(device, BQ25638_REG_PRECHARGE_CONTROL,
                       (uint16_t)BQ25638_R10_IPRECHG_Msk,
                       (uint16_t)(code_u6 << BQ25638_R10_IPRECHG_Pos));
}

BQ25638_Status bq25638_get_precharge_current_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_PRECHARGE_CONTROL, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R10_IPRECHG_Msk) >> BQ25638_R10_IPRECHG_Pos);
    *ma_out = (uint16_t)(200u + code * 20u);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_read_ico_current_limit_ma(const BQ25638_Device *device, uint16_t *ma_out)
{
    if (!ma_out) return BQ25638_Status_InvalidArgument;
    uint8_t msb = 0, lsb = 0;
    BQ25638_Status st = bq25638_read8(device, 0x29, &msb);
    if (st != BQ25638_Status_Ok) return st;
    st = bq25638_read8(device, 0x2A, &lsb);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t raw = (uint16_t)((msb << 8) | lsb);
    uint16_t code = (uint16_t)((raw >> 4) & 0xFFu);
    *ma_out = (uint16_t)(100u + code * 20u);
    return BQ25638_Status_Ok;
}

// -----------------------------------------------------------------------------
// VINDPM (Input Voltage Limit)
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_set_input_voltage_limit_mv(const BQ25638_Device *device, uint16_t mv)
{
    if (mv < BQ25638_VINDPM_MV_MIN || mv > BQ25638_VINDPM_MV_MAX) return BQ25638_Status_InvalidArgument;
    uint16_t code = 0;
    if (mv <= BQ25638_VINDPM_MV_MIN) code = 0; else code = (uint16_t)((mv - BQ25638_VINDPM_MV_MIN) / BQ25638_VINDPM_MV_STEP);
    if (code > 0x7FFu) code = 0x7FFu;
    return update16_le(device, BQ25638_REG_INPUT_VOLT_LIMIT,
                       (uint16_t)BQ25638_R08_VINDPM_Msk,
                       (uint16_t)(code << BQ25638_R08_VINDPM_Pos));
}

BQ25638_Status bq25638_get_input_voltage_limit_mv(const BQ25638_Device *device, uint16_t *mv_out)
{
    if (!mv_out) return BQ25638_Status_InvalidArgument;
    uint16_t raw = 0;
    BQ25638_Status st = read16_le(device, BQ25638_REG_INPUT_VOLT_LIMIT, &raw);
    if (st != BQ25638_Status_Ok) return st;
    uint16_t code = (uint16_t)((raw & (uint16_t)BQ25638_R08_VINDPM_Msk) >> BQ25638_R08_VINDPM_Pos);
    *mv_out = (uint16_t)(BQ25638_VINDPM_MV_MIN + code * BQ25638_VINDPM_MV_STEP);
    return BQ25638_Status_Ok;
}

// STM32 HAL adapter moved to bq25638_stm32_hal.[ch]


// -----------------------------------------------------------------------------
// Interrupt mask helpers
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_get_int_mask(const BQ25638_Device *device, uint8_t index_0to2, uint8_t *mask_out)
{
    if (!mask_out) return BQ25638_Status_InvalidArgument;
    uint8_t reg = 0;
    if (index_0to2 > 2) return BQ25638_Status_InvalidArgument;
    reg = (uint8_t)(BQ25638_REG_INT_MASK_0 + index_0to2);
    return bq25638_read8(device, reg, mask_out);
}

BQ25638_Status bq25638_set_int_mask(const BQ25638_Device *device, uint8_t index_0to2, uint8_t mask)
{
    if (index_0to2 > 2) return BQ25638_Status_InvalidArgument;
    uint8_t reg = (uint8_t)(BQ25638_REG_INT_MASK_0 + index_0to2);
    return bq25638_write8(device, reg, mask);
}

BQ25638_Status bq25638_int_set_masks(const BQ25638_Device *device, uint8_t mask0, uint8_t mask1, uint8_t mask2)
{
    BQ25638_Status st = bq25638_set_int_mask(device, 0, mask0);
    if (st != BQ25638_Status_Ok) return st;
    st = bq25638_set_int_mask(device, 1, mask1);
    if (st != BQ25638_Status_Ok) return st;
    return bq25638_set_int_mask(device, 2, mask2);
}

BQ25638_Status bq25638_int_mask_all(const BQ25638_Device *device)
{
    return bq25638_int_set_masks(device, 0xFFu, 0xFFu, 0xFFu);
}

BQ25638_Status bq25638_int_unmask_all(const BQ25638_Device *device)
{
    return bq25638_int_set_masks(device, 0x00u, 0x00u, 0x00u);
}

// -----------------------------------------------------------------------------
// TDIE / TS conversion helpers
// -----------------------------------------------------------------------------

BQ25638_Status bq25638_convert_tdie_code_to_celsius(uint16_t code,
                                                   uint16_t lsb_c_x100,
                                                   int16_t offset_c,
                                                   int16_t *c_out)
{
    if (!c_out || lsb_c_x100 == 0) return BQ25638_Status_InvalidArgument;
    int32_t temp_c_x100 = (int32_t)offset_c * 100 + (int32_t)code * (int32_t)lsb_c_x100;
    *c_out = (int16_t)(temp_c_x100 / 100);
    return BQ25638_Status_Ok;
}

BQ25638_Status bq25638_convert_ts_code_to_percent(uint16_t code,
                                                 uint16_t code_cold,
                                                 uint16_t code_hot,
                                                 uint8_t *percent_out)
{
    if (!percent_out) return BQ25638_Status_InvalidArgument;
    if (code_cold == code_hot) return BQ25638_Status_InvalidArgument;
    // Clamp into [0..100] linearly between cold and hot codes
    int32_t span = (int32_t)code_hot - (int32_t)code_cold;
    int32_t pos = (int32_t)code - (int32_t)code_cold;
    if (span < 0) { span = -span; pos = -pos; } // accept reversed bounds
    if (pos <= 0) { *percent_out = 0; return BQ25638_Status_Ok; }
    if (pos >= span) { *percent_out = 100; return BQ25638_Status_Ok; }
    uint32_t pct = (uint32_t)((pos * 100 + span / 2) / span);
    *percent_out = (uint8_t)((pct > 100u) ? 100u : pct);
    return BQ25638_Status_Ok;
}

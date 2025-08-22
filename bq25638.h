/**
 * BQ25638 Charger Driver (header)
 *
 * Reusable, platform-agnostic I2C driver with an STM32 HAL adapter for STM32.
 *
 * Notes:
 * - Fill in/verify register map macros against the BQ25638 datasheet before
 *   using high-level helpers. Low-level read/write/update helpers are safe.
 * - Default I2C 7-bit address is commonly 0x6B on TI chargers; verify on your
 *   board (ADDR/OTG pin strapping can change address for some variants).
 */

#ifndef BQ25638_H
#define BQ25638_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>

// -----------------------------------------------------------------------------
// Configuration
// -----------------------------------------------------------------------------

// Default 7-bit I2C address (verify with your hardware/datasheet)
#ifndef BQ25638_I2C_ADDR_DEFAULT
#define BQ25638_I2C_ADDR_DEFAULT 0x6B
#endif

// No platform headers are included here. Platform adapters (e.g., STM32 HAL)
// are provided in separate files to keep this header portable.

// -----------------------------------------------------------------------------
// Status codes
// -----------------------------------------------------------------------------

typedef enum {
    BQ25638_Status_Ok = 0,
    BQ25638_Status_I2cError = -1,
    BQ25638_Status_InvalidArgument = -2,
    BQ25638_Status_Timeout = -3
} BQ25638_Status;

// -----------------------------------------------------------------------------
// Platform-agnostic I2C abstraction
// -----------------------------------------------------------------------------

typedef struct {
    // Write "length" bytes starting at register "reg" to device at 7-bit address
    // Returns 0 on success, else a negative error code
    int (*write_reg)(void *context,
                     uint8_t device_address_7bit,
                     uint8_t reg,
                     const uint8_t *data,
                     uint16_t length);

    // Read "length" bytes starting at register "reg" from device at 7-bit address
    // Returns 0 on success, else a negative error code
    int (*read_reg)(void *context,
                    uint8_t device_address_7bit,
                    uint8_t reg,
                    uint8_t *data,
                    uint16_t length);

    // Opaque pointer passed back to callbacks
    void *context;
} BQ25638_I2cBus;

// -----------------------------------------------------------------------------
// Device object
// -----------------------------------------------------------------------------

typedef struct {
    uint8_t i2c_address_7bit;
    BQ25638_I2cBus bus;
} BQ25638_Device;

// -----------------------------------------------------------------------------
// Register map (aligned with datasheet section 7.6 – verify bitfields)
// These names follow TI charger conventions for convenience.
// -----------------------------------------------------------------------------

#define BQ25638_REG_CHG_CURRENT         0x02  // Charge Current Limit (16-bit)
#define BQ25638_REG_CHG_VOLTAGE         0x04  // Charge Voltage Limit (16-bit)
#define BQ25638_REG_INPUT_CURRENT_LIMIT 0x06  // Input Current Limit (16-bit)
#define BQ25638_REG_INPUT_VOLT_LIMIT    0x08  // Input Voltage Limit (16-bit)
#define BQ25638_REG_IOTG_REGULATION     0x0A  // OTG current regulation (16-bit)
#define BQ25638_REG_VOTG_REGULATION     0x0C  // OTG voltage regulation (16-bit)
#define BQ25638_REG_MIN_SYSTEM_VOLT     0x0E  // Minimal System Voltage (16-bit)
#define BQ25638_REG_PRECHARGE_CONTROL   0x10  // Precharge Control (IPRECHG [9:4], 20mA/LSB)
#define BQ25638_REG_TERMINATION_CONTROL 0x12  // Termination Control (ITERM [9:3], 10mA/LSB)
#define BQ25638_REG_CHG_TIMER_CONTROL   0x14  // Charger Timer Control
#define BQ25638_REG_CHARGER_STATUS_0    0x20  // Charger Status 0
#define BQ25638_REG_SYSTEM_STATUS       0x21  // Charger Status 1
#define BQ25638_REG_FAULT_STATUS        0x22  // FAULT Status 1
#define BQ25638_REG_ADC_CONTROL         0x2B  // ADC Control
#define BQ25638_REG_ADC_CH_DISABLE      0x2C  // ADC Channel Disable
#define BQ25638_REG_ADC_IBUS            0x2D  // IBUS ADC
#define BQ25638_REG_ADC_IBAT            0x2F  // IBAT ADC
#define BQ25638_REG_ADC_VBUS            0x31  // VBUS ADC
#define BQ25638_REG_ADC_VPMID           0x33  // VPMID ADC
#define BQ25638_REG_ADC_VBAT            0x35  // VBAT ADC
#define BQ25638_REG_ADC_VSYS            0x37  // VSYS ADC
#define BQ25638_REG_ADC_TS              0x39  // TS ADC
#define BQ25638_REG_ADC_TDIE            0x3B  // TDIE ADC
#define BQ25638_REG_ADC_ADCIN           0x3D  // ADCIN ADC
#define BQ25638_REG_PART_INFO           0x3F  // Part Information
// BATFET/Ship control: intentionally undefined until confirmed from datasheet

// Interrupt mask registers (route events to INT pin). 0 = unmasked (enabled), 1 = masked.
#define BQ25638_REG_INT_MASK_0          0x26
#define BQ25638_REG_INT_MASK_1          0x27
#define BQ25638_REG_INT_MASK_2          0x28

// Utility macro to define bit masks readably: BQ25638_BIT(3) == 0b00001000
#ifndef BQ25638_BIT
#define BQ25638_BIT(n)                  (1u << (n))
#endif

// ADC control register (0x2B)
// Control bits TBD (enable/continuous/start) → use code paths cautiously until confirmed
// We keep bit masks generic and finalize once table is available
// Address from page 42 summary
// Note: channel result registers are absolute addresses per channel

// ADC control bits (to be finalized from datasheet table)
#define BQ25638_R2B_EN_ADC_Pos          7
#define BQ25638_R2B_EN_ADC_Msk          (1u << BQ25638_R2B_EN_ADC_Pos)
#define BQ25638_R2B_ADC_RATE_Pos        6  // 0=continuous, 1=single
#define BQ25638_R2B_ADC_RATE_Msk        (1u << BQ25638_R2B_ADC_RATE_Pos)
#define BQ25638_R2B_ADC_SAMPLE_Pos      4  // 00=12b,01=11b,10=10b,11=8b
#define BQ25638_R2B_ADC_SAMPLE_Msk      (0x3u << BQ25638_R2B_ADC_SAMPLE_Pos)
#define BQ25638_R2B_ADC_AVG_Pos         3  // 0=single avg,1=running avg
#define BQ25638_R2B_ADC_AVG_Msk         (1u << BQ25638_R2B_ADC_AVG_Pos)
#define BQ25638_R2B_ADC_AVG_INIT_Pos    2  // start averaging using new config
#define BQ25638_R2B_ADC_AVG_INIT_Msk    (1u << BQ25638_R2B_ADC_AVG_INIT_Pos)
#define BQ25638_R2B_DIS_ADCIN_Pos       0  // 0=enable,1=disable
#define BQ25638_R2B_DIS_ADCIN_Msk       (1u << BQ25638_R2B_DIS_ADCIN_Pos)

// ADC channel disable bits in REG0x2C (0=enable,1=disable)
#define BQ25638_R2C_DIS_IBUS_Pos        7
#define BQ25638_R2C_DIS_IBUS_Msk        (1u << BQ25638_R2C_DIS_IBUS_Pos)
#define BQ25638_R2C_DIS_IBAT_Pos        6
#define BQ25638_R2C_DIS_IBAT_Msk        (1u << BQ25638_R2C_DIS_IBAT_Pos)
#define BQ25638_R2C_DIS_VBUS_Pos        5
#define BQ25638_R2C_DIS_VBUS_Msk        (1u << BQ25638_R2C_DIS_VBUS_Pos)
#define BQ25638_R2C_DIS_VBAT_Pos        4
#define BQ25638_R2C_DIS_VBAT_Msk        (1u << BQ25638_R2C_DIS_VBAT_Pos)
#define BQ25638_R2C_DIS_VSYS_Pos        3
#define BQ25638_R2C_DIS_VSYS_Msk        (1u << BQ25638_R2C_DIS_VSYS_Pos)
#define BQ25638_R2C_DIS_TS_Pos          2
#define BQ25638_R2C_DIS_TS_Msk          (1u << BQ25638_R2C_DIS_TS_Pos)
#define BQ25638_R2C_DIS_TDIE_Pos        1
#define BQ25638_R2C_DIS_TDIE_Msk        (1u << BQ25638_R2C_DIS_TDIE_Pos)
#define BQ25638_R2C_DIS_VPMID_Pos       0
#define BQ25638_R2C_DIS_VPMID_Msk       (1u << BQ25638_R2C_DIS_VPMID_Pos)

// (REG0x00 legacy macros removed; BQ25638 uses newer control regs at 0x16/0x18/0x19)

// ---------------- Register 0x02: Charge Current ----------------------
// 16-bit field bit positions (little-endian register format)
// REG0x02: ICHG bits [11:6], step 80mA, min 80mA, max 5040mA
#define BQ25638_R02_ICHG_Pos            6
#define BQ25638_R02_ICHG_Msk            (0x7Fu << BQ25638_R02_ICHG_Pos)

// ---------------- Termination / Precharge ----------------------------
// REG0x12: ITERM [9:3], 10mA/LSB
#define BQ25638_R12_ITERM_Pos           3
#define BQ25638_R12_ITERM_Msk           (0x7Fu << BQ25638_R12_ITERM_Pos)
// REG0x10: IPRECHG [9:4], 20mA/LSB
#define BQ25638_R10_IPRECHG_Pos         4
#define BQ25638_R10_IPRECHG_Msk         (0x3Fu << BQ25638_R10_IPRECHG_Pos)

// ---------------- Register 0x04: Charge Voltage ----------------------
// REG0x04: VREG bits [11:3], step 10mV, 3500–4800mV
#define BQ25638_R04_VREG_Pos            3
#define BQ25638_R04_VREG_Msk            (0x1FFu << BQ25638_R04_VREG_Pos)

// ---------------- Charger Control Registers --------------------------
#define BQ25638_REG_CHARGER_CONTROL_1   0x16
#define BQ25638_REG_CHARGER_CONTROL_3   0x18
#define BQ25638_REG_CHARGER_CONTROL_4   0x19

#define BQ25638_R16_EN_CHG_Pos          5
#define BQ25638_R16_EN_CHG_Msk          (1u << BQ25638_R16_EN_CHG_Pos)
#define BQ25638_R16_EN_HIZ_Pos          4
#define BQ25638_R16_EN_HIZ_Msk          (1u << BQ25638_R16_EN_HIZ_Pos)
#define BQ25638_R16_WD_RST_Pos          2
#define BQ25638_R16_WD_RST_Msk          (1u << BQ25638_R16_WD_RST_Pos)
#define BQ25638_R16_WATCHDOG_Pos        0
#define BQ25638_R16_WATCHDOG_Msk        (0x3u << BQ25638_R16_WATCHDOG_Pos)

#define BQ25638_R18_EN_OTG_Pos          6
#define BQ25638_R18_EN_OTG_Msk          (1u << BQ25638_R18_EN_OTG_Pos)
#define BQ25638_R18_BATFET_CTRL_Pos     0
#define BQ25638_R18_BATFET_CTRL_Msk     (0x3u << BQ25638_R18_BATFET_CTRL_Pos)

#define BQ25638_R19_FORCE_ICO_Pos       1
#define BQ25638_R19_FORCE_ICO_Msk       (1u << BQ25638_R19_FORCE_ICO_Pos)
#define BQ25638_R19_EN_ICO_Pos          0
#define BQ25638_R19_EN_ICO_Msk          (1u << BQ25638_R19_EN_ICO_Pos)

// ---------------- NTC/JEITA Control (REG0x1C..0x1F) -------------------
#define BQ25638_REG_NTC_CONTROL_0       0x1C
#define BQ25638_REG_NTC_CONTROL_1       0x1D
#define BQ25638_REG_NTC_CONTROL_2       0x1E
#define BQ25638_REG_NTC_CONTROL_3       0x1F

// REG0x1C fields (from Table 7-24)
#define BQ25638_R1C_TS_IGNORE_Pos       7
#define BQ25638_R1C_TS_IGNORE_Msk       (1u << BQ25638_R1C_TS_IGNORE_Pos)
#define BQ25638_R1C_CHG_RATE_Pos        5
#define BQ25638_R1C_CHG_RATE_Msk        (0x3u << BQ25638_R1C_CHG_RATE_Pos)   // 00=1C,01=2C,10=4C,11=8C
#define BQ25638_R1C_TS_TH_OTG_HOT_Pos   3
#define BQ25638_R1C_TS_TH_OTG_HOT_Msk   (0x3u << BQ25638_R1C_TS_TH_OTG_HOT_Pos) // 00=55C,01=60C,10=65C,11=disable
#define BQ25638_R1C_TS_TH_OTG_COLD_Pos  2
#define BQ25638_R1C_TS_TH_OTG_COLD_Msk  (1u << BQ25638_R1C_TS_TH_OTG_COLD_Pos) // 0=-10C,1=20C
#define BQ25638_R1C_TS_TH1_Pos          1
#define BQ25638_R1C_TS_TH1_Msk          (1u << BQ25638_R1C_TS_TH1_Pos)   // 0=5C,1=20C
#define BQ25638_R1C_TS_TH6_Pos          0
#define BQ25638_R1C_TS_TH6_Msk          (1u << BQ25638_R1C_TS_TH6_Pos)   // 0=55C,1=60C

typedef enum {
    BQ25638_JeitaChgRate_1C = 0,
    BQ25638_JeitaChgRate_2C = 1,
    BQ25638_JeitaChgRate_4C = 2,
    BQ25638_JeitaChgRate_8C = 3
} BQ25638_JeitaChgRate;

typedef enum {
    BQ25638_OtgCold_Minus10C = 0,
    BQ25638_OtgCold_20C      = 1
} BQ25638_OtgColdSel;

typedef enum {
    BQ25638_OtgHot_55C = 0,
    BQ25638_OtgHot_60C = 1,
    BQ25638_OtgHot_65C = 2,
    BQ25638_OtgHot_Disable = 3
} BQ25638_OtgHotSel;

typedef enum {
    BQ25638_TsTh1_5C  = 0,
    BQ25638_TsTh1_20C = 1
} BQ25638_TsTh1Sel;

typedef enum {
    BQ25638_TsTh6_55C = 0,
    BQ25638_TsTh6_60C = 1
} BQ25638_TsTh6Sel;

// REG0x1D thresholds (Table 7-25)
#define BQ25638_R1D_TS_TH2_Pos          6
#define BQ25638_R1D_TS_TH2_Msk          (0x3u << BQ25638_R1D_TS_TH2_Pos)  // 00=5C,01=7.5C,10=10C,11=12.5C
#define BQ25638_R1D_TS_TH3_Pos          4
#define BQ25638_R1D_TS_TH3_Msk          (0x3u << BQ25638_R1D_TS_TH3_Pos)  // 00=15C,01=17.5C,10=20C,11=22.5C
#define BQ25638_R1D_TS_TH4_Pos          2
#define BQ25638_R1D_TS_TH4_Msk          (0x3u << BQ25638_R1D_TS_TH4_Pos)  // 00=30C,01=32.5C,10=35C,11=37.5C
#define BQ25638_R1D_TS_TH5_Pos          0
#define BQ25638_R1D_TS_TH5_Msk          (0x3u << BQ25638_R1D_TS_TH5_Pos)  // 00=40C,01=42.5C,10=45C,11=50C

typedef enum { BQ25638_TsTh2_5C = 0, BQ25638_TsTh2_7p5C = 1, BQ25638_TsTh2_10C = 2, BQ25638_TsTh2_12p5C = 3 } BQ25638_TsTh2Sel;
typedef enum { BQ25638_TsTh3_15C = 0, BQ25638_TsTh3_17p5C = 1, BQ25638_TsTh3_20C = 2, BQ25638_TsTh3_22p5C = 3 } BQ25638_TsTh3Sel;
typedef enum { BQ25638_TsTh4_30C = 0, BQ25638_TsTh4_32p5C = 1, BQ25638_TsTh4_35C = 2, BQ25638_TsTh4_37p5C = 3 } BQ25638_TsTh4Sel;
typedef enum { BQ25638_TsTh5_40C = 0, BQ25638_TsTh5_42p5C = 1, BQ25638_TsTh5_45C = 2, BQ25638_TsTh5_50C = 3 } BQ25638_TsTh5Sel;

typedef struct {
    BQ25638_TsTh2Sel ts_th2;
    BQ25638_TsTh3Sel ts_th3;
    BQ25638_TsTh4Sel ts_th4;
    BQ25638_TsTh5Sel ts_th5;
} BQ25638_JeitaNtc1;

// REG0x1E (Table 7-26) – WARM/PREWARM VREG and ICHG actions
#define BQ25638_R1E_TS_VSET_WARM_Pos    6
#define BQ25638_R1E_TS_VSET_WARM_Msk    (0x3u << BQ25638_R1E_TS_VSET_WARM_Pos)  // 00:-300mV,01:-200mV,10:-100mV,11:unchanged
#define BQ25638_R1E_TS_ISET_WARM_Pos    4
#define BQ25638_R1E_TS_ISET_WARM_Msk    (0x3u << BQ25638_R1E_TS_ISET_WARM_Pos)  // 00:suspend,01:20%,10:40%,11:unchanged
#define BQ25638_R1E_TS_VSET_PREW_Pos    2
#define BQ25638_R1E_TS_VSET_PREW_Msk    (0x3u << BQ25638_R1E_TS_VSET_PREW_Pos)
#define BQ25638_R1E_TS_ISET_PREW_Pos    0
#define BQ25638_R1E_TS_ISET_PREW_Msk    (0x3u << BQ25638_R1E_TS_ISET_PREW_Pos)

// REG0x1F (Table 7-27) – COOL/PRECOOL VREG and ICHG actions
#define BQ25638_R1F_TS_VSET_COOL_Pos    6
#define BQ25638_R1F_TS_VSET_COOL_Msk    (0x3u << BQ25638_R1F_TS_VSET_COOL_Pos)
#define BQ25638_R1F_TS_ISET_COOL_Pos    4
#define BQ25638_R1F_TS_ISET_COOL_Msk    (0x3u << BQ25638_R1F_TS_ISET_COOL_Pos)
#define BQ25638_R1F_TS_VSET_PRECOOL_Pos 2
#define BQ25638_R1F_TS_VSET_PRECOOL_Msk (0x3u << BQ25638_R1F_TS_VSET_PRECOOL_Pos)
#define BQ25638_R1F_TS_ISET_PRECOOL_Pos 0
#define BQ25638_R1F_TS_ISET_PRECOOL_Msk (0x3u << BQ25638_R1F_TS_ISET_PRECOOL_Pos)

typedef enum { BQ25638_Vset_VREGm300 = 0, BQ25638_Vset_VREGm200 = 1, BQ25638_Vset_VREGm100 = 2, BQ25638_Vset_Unchanged = 3 } BQ25638_VsetSel;
typedef enum { BQ25638_Iset_Suspend = 0, BQ25638_Iset_20pct = 1, BQ25638_Iset_40pct = 2, BQ25638_Iset_Unchanged = 3 } BQ25638_IsetSel;

typedef struct {
    BQ25638_VsetSel vset_warm;
    BQ25638_IsetSel iset_warm;
    BQ25638_VsetSel vset_prewarm;
    BQ25638_IsetSel iset_prewarm;
} BQ25638_JeitaNtc2;

typedef struct {
    BQ25638_VsetSel vset_cool;
    BQ25638_IsetSel iset_cool;
    BQ25638_VsetSel vset_precool;
    BQ25638_IsetSel iset_precool;
} BQ25638_JeitaNtc3;

// APIs for NTC Control 1–3
BQ25638_Status bq25638_ntc1_set(const BQ25638_Device *device, const BQ25638_JeitaNtc1 *cfg);
BQ25638_Status bq25638_ntc1_get(const BQ25638_Device *device, BQ25638_JeitaNtc1 *cfg_out);
BQ25638_Status bq25638_ntc2_set(const BQ25638_Device *device, const BQ25638_JeitaNtc2 *cfg);
BQ25638_Status bq25638_ntc2_get(const BQ25638_Device *device, BQ25638_JeitaNtc2 *cfg_out);
BQ25638_Status bq25638_ntc3_set(const BQ25638_Device *device, const BQ25638_JeitaNtc3 *cfg);
BQ25638_Status bq25638_ntc3_get(const BQ25638_Device *device, BQ25638_JeitaNtc3 *cfg_out);

// Convenience: apply a conservative JEITA preset for common 10k (103-class) NTC
BQ25638_Status bq25638_apply_jeita_preset_103ntc_conservative(const BQ25638_Device *device);
// ---------------- Register 0x07: OTG/Boost ---------------------------
#define BQ25638_R07_OTG_EN_Pos          5
#define BQ25638_R07_OTG_EN_Msk          (1u << BQ25638_R07_OTG_EN_Pos)

// ---------------- Status and Fault decoding --------------------------
// REG0x20 Charger_Status_0
#define BQ25638_R20_PG_STAT_Pos         7
#define BQ25638_R20_PG_STAT_Msk         (1u << BQ25638_R20_PG_STAT_Pos)
#define BQ25638_R20_VSYS_STAT_Pos       4
#define BQ25638_R20_VSYS_STAT_Msk       (1u << BQ25638_R20_VSYS_STAT_Pos)
#define BQ25638_R20_IINDPM_STAT_Pos     3
#define BQ25638_R20_IINDPM_STAT_Msk     (1u << BQ25638_R20_IINDPM_STAT_Pos)
#define BQ25638_R20_VINDPM_STAT_Pos     2
#define BQ25638_R20_VINDPM_STAT_Msk     (1u << BQ25638_R20_VINDPM_STAT_Pos)
#define BQ25638_R20_SAFETY_TMR_STAT_Pos 1
#define BQ25638_R20_SAFETY_TMR_STAT_Msk (1u << BQ25638_R20_SAFETY_TMR_STAT_Pos)
#define BQ25638_R20_WD_STAT_Pos         0
#define BQ25638_R20_WD_STAT_Msk         (1u << BQ25638_R20_WD_STAT_Pos)

// REG0x21 Charger_Status_1
#define BQ25638_R21_ICO_STAT_Pos        6
#define BQ25638_R21_ICO_STAT_Msk        (0x3u << BQ25638_R21_ICO_STAT_Pos)
#define BQ25638_R21_CHG_STAT_Pos        3
#define BQ25638_R21_CHG_STAT_Msk        (0x7u << BQ25638_R21_CHG_STAT_Pos)
#define BQ25638_R21_VBUS_STAT_Pos       0
#define BQ25638_R21_VBUS_STAT_Msk       (0x7u << BQ25638_R21_VBUS_STAT_Pos)

// REG0x22 Fault_Status
#define BQ25638_R22_TS_STAT_Pos         0
#define BQ25638_R22_TS_STAT_Msk         (0x7u << BQ25638_R22_TS_STAT_Pos)

// ---------------- Register 0x09: Fault Status ------------------------
// Fault status bits moved; finalize once decoding map is confirmed

// ---------------- Register 0x0A: Device/Revision ---------------------
#define BQ25638_R0A_DEV_REV_Pos         0
#define BQ25638_R0A_DEV_REV_Msk         (0x7u << BQ25638_R0A_DEV_REV_Pos)

// ---------------- Register 0x01: Power-On Config (MIN_SYS_V, BOOST LIM)
// Positions are placeholders – verify with datasheet table.
// REG0x06: IINDPM bits [11:4], step 20mA, 100–3200mA
#define BQ25638_R06_IINDPM_Pos          4
#define BQ25638_R06_IINDPM_Msk          (0xFFu << BQ25638_R06_IINDPM_Pos)

// REG0x08: VINDPM bits [13:5], step 40mV, 3800–16800mV
#define BQ25638_R08_VINDPM_Pos          5
#define BQ25638_R08_VINDPM_Msk          (0x7FFu << BQ25638_R08_VINDPM_Pos)

// REG0x0A: IOTG bits [11:4], step 20mA, 100–3200mA
#define BQ25638_R0A_IOTG_Pos            4
#define BQ25638_R0A_IOTG_Msk            (0xFFu << BQ25638_R0A_IOTG_Pos)

// REG0x0C: VOTG bits [12:6], step 80mV, 3840–9600mV
#define BQ25638_R0C_VOTG_Pos            6
#define BQ25638_R0C_VOTG_Msk            (0x7Fu << BQ25638_R0C_VOTG_Pos)

// REG0x0E: VSYSMIN bits [11:6], step 80mV, 2560–3840mV
#define BQ25638_R0E_VSYSMIN_Pos         6
#define BQ25638_R0E_VSYSMIN_Msk         (0x3Fu << BQ25638_R0E_VSYSMIN_Pos)

// ---------------- Register 0x07: OTG/Boost Control -------------------
// Positions are placeholders – verify with datasheet table.
// REG0x0C: VOTG regulation; bit field definition to be finalized from table

// ---------------- Charger Timer Control (0x14) -----------------------
#define BQ25638_REG_CHG_TIMER_CONTROL   0x14
#define BQ25638_R14_EN_SAFETY_TMRS_Pos  2
#define BQ25638_R14_EN_SAFETY_TMRS_Msk  (1u << BQ25638_R14_EN_SAFETY_TMRS_Pos)

// BATFET/Ship bits will be defined when register and fields are confirmed

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------

// Initialize device struct with provided I2C callbacks and address.
// Does not touch the hardware; safe to call early during system init.
void bq25638_init(BQ25638_Device *device,
                  const BQ25638_I2cBus *bus,
                  uint8_t i2c_address_7bit);

// Low-level register access helpers
BQ25638_Status bq25638_read8(const BQ25638_Device *device, uint8_t reg, uint8_t *value_out);
BQ25638_Status bq25638_write8(const BQ25638_Device *device, uint8_t reg, uint8_t value);
BQ25638_Status bq25638_update_bits(const BQ25638_Device *device,
                                   uint8_t reg,
                                   uint8_t mask,
                                   uint8_t value_shifted);

// Utility: read-modify-write single-bit convenience
static inline BQ25638_Status bq25638_update_bit(const BQ25638_Device *device,
                                                uint8_t reg,
                                                uint8_t bit_mask,
                                                uint8_t set)
{
    return bq25638_update_bits(device, reg, bit_mask, set ? bit_mask : 0u);
}

// Example high-level helpers (require verified register map before use)
// Enable/disable high-impedance mode (input disabled). Verify bit location.
BQ25638_Status bq25638_set_high_impedance_mode(const BQ25638_Device *device, uint8_t enable);

// Enable/disable charging (verify bit position/register for BQ25638 specifically)
BQ25638_Status bq25638_set_charger_enable(const BQ25638_Device *device, uint8_t enable);

// Read system and fault status bytes (addresses must be verified)
BQ25638_Status bq25638_get_system_status(const BQ25638_Device *device, uint8_t *status_out);
BQ25638_Status bq25638_get_fault_status(const BQ25638_Device *device, uint8_t *fault_out);

// Optional: probe device ID (address must be verified for BQ25638)
BQ25638_Status bq25638_read_device_id(const BQ25638_Device *device, uint8_t *id_out);

// Convenience status helpers (decoded bits)
BQ25638_Status bq25638_is_power_good(const BQ25638_Device *device, uint8_t *pg_out);
BQ25638_Status bq25638_get_charge_state(const BQ25638_Device *device, uint8_t *chg_state_out);
BQ25638_Status bq25638_get_ntc_fault_code(const BQ25638_Device *device, uint8_t *ntc_code_out);

// Read all primary status bytes at once. Beginner note: many TI chargers
// clear latched interrupts when status registers are read.
BQ25638_Status bq25638_read_all_status(const BQ25638_Device *device,
                                       uint8_t *status0_out,
                                       uint8_t *status1_out,
                                       uint8_t *fault_out);

// Clear pending interrupts by reading status/fault registers.
BQ25638_Status bq25638_clear_interrupts(const BQ25638_Device *device);

// -----------------------------------------------------------------------------
// High-level convenience APIs (parameterized scaling)
// The step sizes/ranges are exposed via macros below for easy alignment to datasheet.
// -----------------------------------------------------------------------------

// Input current limit (REG00 IINLIM)
BQ25638_Status bq25638_set_input_current_limit_ma(const BQ25638_Device *device, uint16_t ma);
BQ25638_Status bq25638_get_input_current_limit_ma(const BQ25638_Device *device, uint16_t *ma_out);

// Charge current (REG02 ICHG)
BQ25638_Status bq25638_set_charge_current_ma(const BQ25638_Device *device, uint16_t ma);
BQ25638_Status bq25638_get_charge_current_ma(const BQ25638_Device *device, uint16_t *ma_out);

// Termination current (REG03 ITERM)
BQ25638_Status bq25638_set_termination_current_ma(const BQ25638_Device *device, uint16_t ma);
BQ25638_Status bq25638_get_termination_current_ma(const BQ25638_Device *device, uint16_t *ma_out);

// Charge voltage regulation (REG04 VREG)
BQ25638_Status bq25638_set_charge_voltage_mv(const BQ25638_Device *device, uint16_t mv);
BQ25638_Status bq25638_get_charge_voltage_mv(const BQ25638_Device *device, uint16_t *mv_out);

// Minimum system voltage (REG01 MIN_SYS_V) – controls VSYS floor via NVDC
BQ25638_Status bq25638_set_min_system_voltage_mv(const BQ25638_Device *device, uint16_t mv);
BQ25638_Status bq25638_get_min_system_voltage_mv(const BQ25638_Device *device, uint16_t *mv_out);

// OTG/Boost
BQ25638_Status bq25638_set_otg_enabled(const BQ25638_Device *device, uint8_t enable);
BQ25638_Status bq25638_set_boost_voltage_mv(const BQ25638_Device *device, uint16_t mv);
BQ25638_Status bq25638_set_boost_current_limit_ma(const BQ25638_Device *device, uint16_t ma);
// Getters for OTG/Boost
BQ25638_Status bq25638_get_boost_voltage_mv(const BQ25638_Device *device, uint16_t *mv_out);
BQ25638_Status bq25638_get_boost_current_limit_ma(const BQ25638_Device *device, uint16_t *ma_out);

// Watchdog and safety timer
typedef enum {
    BQ25638_Watchdog_Off = 0,   // often 00 disables; verify in datasheet
    BQ25638_Watchdog_40s = 1,
    BQ25638_Watchdog_80s = 2,
    BQ25638_Watchdog_160s = 3
} BQ25638_Watchdog_Period;

BQ25638_Status bq25638_set_watchdog_period(const BQ25638_Device *device, BQ25638_Watchdog_Period period);
BQ25638_Status bq25638_kick_watchdog(const BQ25638_Device *device);
BQ25638_Status bq25638_set_safety_timer_enabled(const BQ25638_Device *device, uint8_t enable);

// JEITA/NTC control (initially partial: NTC Control 0)
typedef struct {
    uint8_t  ts_ignore;            // 1 = ignore TS feedback
    BQ25638_JeitaChgRate chg_rate; // 1C/2C/4C/8C scaling for foldback tables
    BQ25638_OtgColdSel otg_cold;   // OTG cold threshold selection
    BQ25638_OtgHotSel  otg_hot;    // OTG hot threshold selection
    BQ25638_TsTh1Sel   ts_th1;     // 5C or 20C
    BQ25638_TsTh6Sel   ts_th6;     // 55C or 60C
} BQ25638_JeitaNtc0;

BQ25638_Status bq25638_ntc0_set(const BQ25638_Device *device, const BQ25638_JeitaNtc0 *cfg);
BQ25638_Status bq25638_ntc0_get(const BQ25638_Device *device, BQ25638_JeitaNtc0 *cfg_out);
BQ25638_Status bq25638_get_jeita_status(const BQ25638_Device *device, uint8_t *zone_code_out);

// BATFET / ship-mode helpers (register locations are placeholders; confirm with datasheet)
BQ25638_Status bq25638_set_batfet_enabled(const BQ25638_Device *device, uint8_t enable);
BQ25638_Status bq25638_enter_ship_mode(const BQ25638_Device *device);
BQ25638_Status bq25638_exit_ship_mode(const BQ25638_Device *device);

// -----------------------------------------------------------------------------
// ICO (Input Current Optimizer)
// -----------------------------------------------------------------------------
BQ25638_Status bq25638_start_ico(const BQ25638_Device *device);
BQ25638_Status bq25638_is_ico_done(const BQ25638_Device *device, uint8_t *done_out);

// -----------------------------------------------------------------------------
// ADC control and readings (12-bit). Verify register addresses and scaling.
// -----------------------------------------------------------------------------

// Enable/disable ADC and continuous mode
BQ25638_Status bq25638_adc_set_enabled(const BQ25638_Device *device, uint8_t enable, uint8_t continuous);

// Start a single-shot conversion (if not in continuous)
BQ25638_Status bq25638_adc_start_single(const BQ25638_Device *device);

// Configure ADC resolution/averaging and ADCIN enable
typedef enum {
    BQ25638_AdcRes_12b = 0,
    BQ25638_AdcRes_11b = 1,
    BQ25638_AdcRes_10b = 2,
    BQ25638_AdcRes_8b  = 3
} BQ25638_AdcResolution;

BQ25638_Status bq25638_adc_configure(const BQ25638_Device *device,
                                     BQ25638_AdcResolution resolution,
                                     uint8_t running_average_enable,
                                     uint8_t average_init,
                                     uint8_t adcin_enable);

typedef enum {
    BQ25638_AdcChan_Ibus,
    BQ25638_AdcChan_Ibat,
    BQ25638_AdcChan_Vbus,
    BQ25638_AdcChan_Vbat,
    BQ25638_AdcChan_Vsys,
    BQ25638_AdcChan_Ts,
    BQ25638_AdcChan_Tdie,
    BQ25638_AdcChan_Vpmid
} BQ25638_AdcChannel;

BQ25638_Status bq25638_adc_set_channel_enabled(const BQ25638_Device *device,
                                               BQ25638_AdcChannel channel,
                                               uint8_t enable);

// Absolute addresses for channel results (MSB:LSB)
#define BQ25638_REG_ADC_RES_IBUS   0x2D
#define BQ25638_REG_ADC_RES_IBAT   0x2F
#define BQ25638_REG_ADC_RES_VBUS   0x31
#define BQ25638_REG_ADC_RES_VPMID  0x33
#define BQ25638_REG_ADC_RES_VBAT   0x35
#define BQ25638_REG_ADC_RES_VSYS   0x37
#define BQ25638_REG_ADC_RES_TS     0x39
#define BQ25638_REG_ADC_RES_TDIE   0x3B
#define BQ25638_REG_ADC_RES_ADCIN  0x3D

// Per-channel LSB scaling (placeholders – set per datasheet)
// Per-channel LSB scaling and field shifts (integer-friendly)
#define BQ25638_ADC_IBUS_SHIFT         1    // bits 15:1
#define BQ25638_ADC_IBAT_SHIFT         3    // bits 15:3
#define BQ25638_ADC_VBUS_SHIFT         2    // bits 14:2
#define BQ25638_ADC_VPMID_SHIFT        2
#define BQ25638_ADC_VBAT_SHIFT         1    // bits 12:1
#define BQ25638_ADC_VSYS_SHIFT         1
#define BQ25638_ADC_TS_SHIFT           0    // bits 11:0
#define BQ25638_ADC_TDIE_SHIFT         0
#define BQ25638_ADC_ADCIN_SHIFT        0

// LSBs (x10 where fractional)
#define BQ25638_ADC_IBUS_LSB_mA_X10    25   // 2.5 mA/LSB
#define BQ25638_ADC_IBAT_LSB_mA        5    // 5 mA/LSB
#define BQ25638_ADC_VBUS_LSB_mV        5    // 5 mV/LSB
#define BQ25638_ADC_VPMID_LSB_mV       5
#define BQ25638_ADC_VBAT_LSB_mV_X100   125  // 1.25 mV/LSB
#define BQ25638_ADC_VSYS_LSB_mV_X100   125
#define BQ25638_ADC_ADCIN_LSB_mV_QTR   1    // 0.25 mV/LSB (handled as code*1/4)

// High-level channel-specific getters
BQ25638_Status bq25638_adc_read_vbus_mv(const BQ25638_Device *device, uint16_t *mv_out);
BQ25638_Status bq25638_adc_read_vbat_mv(const BQ25638_Device *device, uint16_t *mv_out);
BQ25638_Status bq25638_adc_read_vsys_mv(const BQ25638_Device *device, uint16_t *mv_out);
BQ25638_Status bq25638_adc_read_ibus_ma(const BQ25638_Device *device, uint16_t *ma_out);
BQ25638_Status bq25638_adc_read_ibat_ma(const BQ25638_Device *device, uint16_t *ma_out);
BQ25638_Status bq25638_adc_read_ts_raw(const BQ25638_Device *device, uint16_t *raw_out);
BQ25638_Status bq25638_adc_read_adcin_mv(const BQ25638_Device *device, uint16_t *mv_out);

// Precharge current
BQ25638_Status bq25638_set_precharge_current_ma(const BQ25638_Device *device, uint16_t ma);
BQ25638_Status bq25638_get_precharge_current_ma(const BQ25638_Device *device, uint16_t *ma_out);

// ICO current limit (when ICO enabled)
BQ25638_Status bq25638_read_ico_current_limit_ma(const BQ25638_Device *device, uint16_t *ma_out);

// Input voltage limit (VINDPM) set/get
BQ25638_Status bq25638_set_input_voltage_limit_mv(const BQ25638_Device *device, uint16_t mv);
BQ25638_Status bq25638_get_input_voltage_limit_mv(const BQ25638_Device *device, uint16_t *mv_out);

// -----------------------------------------------------------------------------
// Interrupt mask helpers (0x26..0x28). Beginner note: mask=1 disables interrupt.
// -----------------------------------------------------------------------------
BQ25638_Status bq25638_get_int_mask(const BQ25638_Device *device, uint8_t index_0to2, uint8_t *mask_out);
BQ25638_Status bq25638_set_int_mask(const BQ25638_Device *device, uint8_t index_0to2, uint8_t mask);

// Convenience helpers to set all mask bytes at once
BQ25638_Status bq25638_int_set_masks(const BQ25638_Device *device, uint8_t mask0, uint8_t mask1, uint8_t mask2);
BQ25638_Status bq25638_int_mask_all(const BQ25638_Device *device);
BQ25638_Status bq25638_int_unmask_all(const BQ25638_Device *device);

// -----------------------------------------------------------------------------
// TDIE and TS conversion helpers (parameterized to avoid hard-coding assumptions)
// -----------------------------------------------------------------------------
// Convert TDIE ADC code to Celsius using integer math:
// result_C = offset_C + code * lsb_C_x100 / 100
BQ25638_Status bq25638_convert_tdie_code_to_celsius(uint16_t code,
                                                   uint16_t lsb_c_x100,
                                                   int16_t offset_c,
                                                   int16_t *c_out);

// Map TS code linearly between two calibration points to a 0..100% range.
// Useful to present a simple "temperature percent" between cold and hot thresholds.
BQ25638_Status bq25638_convert_ts_code_to_percent(uint16_t code,
                                                 uint16_t code_cold,
                                                 uint16_t code_hot,
                                                 uint8_t *percent_out);
// -----------------------------------------------------------------------------
// Validation helper (non-destructive, restores original values)
// -----------------------------------------------------------------------------

typedef struct {
    uint8_t wdt_roundtrip_ok;
    uint8_t min_sys_v_roundtrip_ok;
    uint8_t vreg_roundtrip_ok;
    uint8_t ichg_roundtrip_ok;
    uint8_t iinlim_roundtrip_ok;
} BQ25638_ValidationReport;

// Performs a small set of write/read roundtrip tests for key fields using the
// high-level API. Original register values are restored before returning.
// Returns Ok if all sub-tests pass; report indicates per-field results.
BQ25638_Status bq25638_validate_registers(const BQ25638_Device *device,
                                          BQ25638_ValidationReport *report_out);

// -----------------------------------------------------------------------------
// Scaling constants (verify against datasheet and adjust to your design)
// -----------------------------------------------------------------------------

// IINLIM (IINDPM): 100..3200mA, step 20mA
#ifndef BQ25638_IINLIM_MA_MIN
#define BQ25638_IINLIM_MA_MIN 100u
#endif
#ifndef BQ25638_IINLIM_MA_STEP
#define BQ25638_IINLIM_MA_STEP 20u
#endif
#ifndef BQ25638_IINLIM_MA_MAX
#define BQ25638_IINLIM_MA_MAX 3200u  // device supports up to ~3.2A input limit
#endif

// ICHG: 0..127 codes, 80mA steps (confirmed), min 0mA
#ifndef BQ25638_ICHG_MA_MIN
#define BQ25638_ICHG_MA_MIN 0u
#endif
#ifndef BQ25638_ICHG_MA_STEP
#define BQ25638_ICHG_MA_STEP 80u
#endif
#ifndef BQ25638_ICHG_MA_MAX
#define BQ25638_ICHG_MA_MAX 5000u  // device charge current up to 5A
#endif

// ITERM: placeholder 10mA steps, min 30mA (datasheet states 30..1000mA)
#ifndef BQ25638_ITERM_MA_MIN
#define BQ25638_ITERM_MA_MIN 30u
#endif
#ifndef BQ25638_ITERM_MA_STEP
#define BQ25638_ITERM_MA_STEP 10u
#endif
#ifndef BQ25638_ITERM_MA_MAX
#define BQ25638_ITERM_MA_MAX 1000u
#endif

// VREG: 3500..4800mV, 10mV steps
#ifndef BQ25638_VREG_MV_MIN
#define BQ25638_VREG_MV_MIN 3500u
#endif
#ifndef BQ25638_VREG_MV_STEP
#define BQ25638_VREG_MV_STEP 10u
#endif
#ifndef BQ25638_VREG_MV_MAX
#define BQ25638_VREG_MV_MAX 4800u
#endif

// MIN_SYS_V: 2560..3840mV, 80mV steps
#ifndef BQ25638_MIN_SYS_V_MV_MIN
#define BQ25638_MIN_SYS_V_MV_MIN 2560u
#endif
#ifndef BQ25638_MIN_SYS_V_MV_STEP
#define BQ25638_MIN_SYS_V_MV_STEP 80u
#endif
#ifndef BQ25638_MIN_SYS_V_MV_MAX
#define BQ25638_MIN_SYS_V_MV_MAX 3840u
#endif

// BOOSTV: placeholder 3840mV min, 64mV steps (verify)
#ifndef BQ25638_BOOSTV_MV_MIN
#define BQ25638_BOOSTV_MV_MIN 3840u
#endif
#ifndef BQ25638_BOOSTV_MV_STEP
#define BQ25638_BOOSTV_MV_STEP 64u
#endif
#ifndef BQ25638_BOOSTV_MV_MAX
#define BQ25638_BOOSTV_MV_MAX 9600u
#endif

// VINDPM: 3800..16800mV, 40mV steps
#ifndef BQ25638_VINDPM_MV_MIN
#define BQ25638_VINDPM_MV_MIN 3800u
#endif
#ifndef BQ25638_VINDPM_MV_STEP
#define BQ25638_VINDPM_MV_STEP 40u
#endif
#ifndef BQ25638_VINDPM_MV_MAX
#define BQ25638_VINDPM_MV_MAX 16800u
#endif


#ifdef __cplusplus
}
#endif

#endif // BQ25638_H



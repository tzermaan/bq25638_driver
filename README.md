# BQ25638 Charger Driver for STM32 (and other MCUs)

This folder contains a reusable, platform-agnostic C driver for the TI BQ25638 battery charger with:
- Core driver: `bq25638.h/.c`
- STM32U0 HAL adapter: `bq25638_stm32_hal.h/.c`
- Helper API for power‑bank use cases: `bq25638_helper_api.h/.c`

The driver exposes high‑level setters/getters in physical units (mA, mV), performs input validation, and supports 16‑bit configuration fields safely via little‑endian read/modify/write helpers.

## TL;DR: 90‑second setup
1. Wire I2C and INT (INT is open‑drain, active‑low; add pull‑up).
2. Create a `BQ25638_Device` and initialize with your I2C bus (STM32: `bq25638_init_with_stm32_hal`).
3. Apply a default profile: `bq25638_apply_default_liion_4p2v_2500mah`.
4. Read telemetry once: `bq25638_read_power_telemetry`.
5. (Optional) Enable 5.1 V OTG: `bq25638_configure_otg_profile(&bq, 5100, 1500)`.

## Feature highlights
- Platform‑agnostic core; thin STM32 HAL adapter.
- Safe 16‑bit register RMW (handles fields spanning bytes).
- High‑level APIs in mA/mV with range checking.
- ADC helpers for VBAT/VSYS/VBUS/IBAT/IBUS/TS/ADCIN.
- INT helpers (`get/set` masks, read/clear status) and symbolic masks for status decoding.

## Chip features and how this driver covers them

- Input power management
  - Input current limit (IINDPM): set/get in mA.
    - API: `bq25638_set_input_current_limit_ma`, `bq25638_get_input_current_limit_ma`.
  - Input voltage limit (VINDPM): set/get in mV to hold adapter above a floor.
    - API: `bq25638_set_input_voltage_limit_mv`, `bq25638_get_input_voltage_limit_mv`.
  - Input Current Optimizer (ICO): automatically finds the maximum safe input current.
    - API: `bq25638_start_ico`, `bq25638_is_ico_done`, `bq25638_start_ico_and_wait` (helper),
           `bq25638_read_ico_current_limit_ma`.

- Battery charging control
  - Charge current (ICHG) in mA: `bq25638_set/get_charge_current_ma`.
  - Charge voltage (VREG) in mV: `bq25638_set/get_charge_voltage_mv`.
  - Termination current (ITERM) in mA: `bq25638_set/get_termination_current_ma`.
  - Precharge current (IPRECHG) in mA: `bq25638_set/get_precharge_current_ma`.
  - Minimum system voltage (VSYSMIN) in mV: `bq25638_set/get_min_system_voltage_mv`.
  - Charger enable: `bq25638_set_charger_enable`.
  - Safety timer: `bq25638_set_safety_timer_enabled`.
  - Watchdog: `bq25638_set_watchdog_period`, `bq25638_kick_watchdog`.

- System/boost/OTG
  - Enable boost/OTG: `bq25638_set_otg_enabled`.
  - Boost voltage (VOTG) in mV: `bq25638_set/get_boost_voltage_mv`.
  - Boost current limit (selector): `bq25638_set/get_boost_current_limit_ma`.
  - Helper profiles: `bq25638_configure_otg_profile`, `bq25638_prepare_otg_profile_*`, `bq25638_set_otg_output_enable`.

- ADC telemetry (12‑bit)
  - VBUS, VBAT, VSYS, IBUS, IBAT, TS, ADCIN.
    - API: `bq25638_adc_set_enabled`, `bq25638_adc_start_single`, `bq25638_adc_configure`,
           `bq25638_adc_set_channel_enabled`, and per‑channel getters
           (`bq25638_adc_read_vbus_mv`, `..._vbat_mv`, `..._vsys_mv`, `..._ibus_ma`, `..._ibat_ma`, `..._ts_raw`, `..._adcin_mv`).
  - Convenience: `bq25638_read_power_telemetry` reads a snapshot of key channels.

- Status, fault, and interrupts
  - Read/clear status/fault: `bq25638_read_all_status`, `bq25638_clear_interrupts`.
  - Mask/unmask interrupts (0x26–0x28): `bq25638_get/set_int_mask`,
    `bq25638_int_set_masks`, `bq25638_int_mask_all`, `bq25638_int_unmask_all`.
  - Symbolic masks and examples included in this README.

- Low‑power/idle helper
  - `bq25638_configure_ultra_low_power_idle` sets VSYS floor, disables charger/safety timer,
    controls input Hi‑Z, and configures WDT as requested.

### JEITA/NTC and BATFET support
- JEITA/NTC Control 0 (REG0x1C): supported
  - Set/get: `bq25638_ntc0_set`, `bq25638_ntc0_get` for `TS_IGNORE`, `CHG_RATE`, `TS_TH1`, `TS_TH6`, `TS_TH_OTG_COLD/HOT`.
  - Use with section 7.3.5.4 and Table 7‑3 to select foldback relative to your battery C‑rate.
- Remaining TS thresholds and foldbacks (REG0x1D–0x1F): can be added similarly once project needs them.
- BATFET/Ship (REG0x18 bits [1:0]): supported
  - `bq25638_set_batfet_enabled(enable)` maps to 00 (on) / 01 (shutdown).
  - `bq25638_enter_ship_mode()` sets 10 (ultra‑low power); `bq25638_exit_ship_mode()` sets 11 (system reset).
  - Read 7.3.9 carefully; ship entry is only valid with adapter absent; exit may require QON low or VBUS plug‑in depending on mode.

#### JEITA quick config for common 10 kΩ NTC (103‑class)
Most 10 kΩ @25°C NTCs (e.g., Murata `NTCG103JX103DT1S`) match the datasheet’s 103AT class used in JEITA tables. Use TI’s recommended divider (TS to ground): `RT1 ≈ 5.23 kΩ` (to REGEN/TS_BIAS) and `RT2 ≈ 30.1 kΩ` to ground. Then program:
```c
// Configure basic JEITA selections (no derating zones beyond NTC0 here)
BQ25638_JeitaNtc0 j0 = {
    .ts_ignore = 0,                              // use TS feedback
    .chg_rate  = BQ25638_JeitaChgRate_1C,       // foldback table assumes 1C
    .otg_cold  = BQ25638_OtgCold_Minus10C,      // OTG suspend below −10°C
    .otg_hot   = BQ25638_OtgHot_60C,            // OTG suspend above 60°C
    .ts_th1    = BQ25638_TsTh1_5C,              // low JEITA boundary = 5°C
    .ts_th6    = BQ25638_TsTh6_60C              // high JEITA boundary = 60°C
};
bq25638_ntc0_set(&bq, &j0);
```
Notes:
- If your battery vendor specifies a different C‑rate, set `chg_rate` to 2C/4C/8C so Table 7‑3 applies correctly.
- Keep the application generic by using the above without naming the end product.

#### Optional: set mid‑zone foldbacks (PRECOOL/COOL, PREWARM/WARM)
```c
// Reduce VREG and ICHG in warm and prewarm zones; suspend or reduce in cool zones
BQ25638_JeitaNtc2 j2 = {
    .vset_warm    = BQ25638_Vset_VREGm200,
    .iset_warm    = BQ25638_Iset_40pct,
    .vset_prewarm = BQ25638_Vset_VREGm300,
    .iset_prewarm = BQ25638_Iset_20pct,
};
bq25638_ntc2_set(&bq, &j2);

BQ25638_JeitaNtc3 j3 = {
    .vset_cool     = BQ25638_Vset_VREGm200,
    .iset_cool     = BQ25638_Iset_20pct,
    .vset_precool  = BQ25638_Vset_VREGm100,
    .iset_precool  = BQ25638_Iset_40pct,
};
bq25638_ntc3_set(&bq, &j3);
```
Tune these per your battery vendor guidance; values above are examples.

#### One‑call conservative preset for common 10 kΩ NTC
```c
// Programs REG0x1C..0x1F to conservative defaults for 103‑class NTCs
bq25638_apply_jeita_preset_103ntc_conservative(&bq);
```

## Quick reference (ranges and steps)

| Parameter | Range | Step | Register / Field | Primary API |
| --- | --- | --- | --- | --- |
| Input current limit (IINDPM) | 100–3200 mA | 20 mA | `0x06[11:4]` | `bq25638_set/get_input_current_limit_ma` |
| Input voltage limit (VINDPM) | 3.8–16.8 V | 40 mV | `0x08[13:5]` | `bq25638_set/get_input_voltage_limit_mv` |
| Charge current (ICHG) | 0–5.0 A | 80 mA | `0x02[11:6]` | `bq25638_set/get_charge_current_ma` |
| Termination current (ITERM) | 30–1000 mA | 10 mA | `0x12[9:3]` | `bq25638_set/get_termination_current_ma` |
| Charge voltage (VREG) | 3.50–4.80 V | 10 mV | `0x04[11:3]` | `bq25638_set/get_charge_voltage_mv` |
| Min system voltage (VSYSMIN) | 2.56–3.84 V | 80 mV | `0x0E[11:6]` | `bq25638_set/get_min_system_voltage_mv` |
| Boost voltage (VOTG) | 3.84–9.60 V | 64/80 mV (per datasheet) | `0x0C[12:6]` | `bq25638_set/get_boost_voltage_mv` |
| Boost current select | 1000/1500/2100/3200 mA | n/a | control bits (see `0x16/0x18`) | `bq25638_set/get_boost_current_limit_ma` |
| JEITA CHG_RATE | 1C / 2C / 4C / 8C | enum | `0x1C[6:5]` | `bq25638_ntc0_set/get` |
| JEITA TS_TH1..TH6 | per Table 7‑2 | enum | `0x1C`, `0x1D` | `bq25638_ntc0_set/get`, `bq25638_ntc1_set/get` |
| JEITA foldbacks (VREG/ICHG) | −300/−200/−100 mV; suspend/20%/40%/unchanged | enum | `0x1E`, `0x1F` | `bq25638_ntc2_set/get`, `bq25638_ntc3_set/get` |
| ADC VBAT/VSYS LSB | 1.25 mV | — | channel regs | `bq25638_adc_read_vbat_mv/vsys_mv` |
| ADC VBUS LSB | 5 mV | — | channel regs | `bq25638_adc_read_vbus_mv` |
| ADC IBAT LSB | 5 mA | — | channel regs | `bq25638_adc_read_ibat_ma` |
| ADC IBUS LSB | 2.5 mA | — | channel regs | `bq25638_adc_read_ibus_ma` |

Notes:
- Exact VOTG step granularity varies by sub‑range; driver performs proper code mapping.
- See datasheet section 7.6 for full bit definitions; this table lists commonly used fields.

## Files
- `bq25638.h/.c`: Platform‑agnostic driver (no HAL includes). You provide `BQ25638_I2cBus` callbacks.
- `bq25638_stm32_hal.h/.c`: Optional STM32 adapter that wraps an `I2C_HandleTypeDef` into `BQ25638_I2cBus`.
- `bq25638_helper_api.h/.c`: Application‑level helpers (OTG profiles, low‑power idle, charge profiles, telemetry).

## Quick Start (STM32 HAL)
```c
#include "bq25638_stm32_hal.h"
#include "bq25638_helper_api.h"

I2C_HandleTypeDef hi2c1; // init via CubeMX/HAL
BQ25638_Device bq;

void app_init(void) {
    // Create bus from HAL and init device at default 7‑bit addr 0x6B (verify on your board)
    bq25638_init_with_stm32_hal(&bq, &hi2c1, BQ25638_I2C_ADDR_DEFAULT, 50);

    // Apply a default Li‑ion 4.2V, 2500mAh (1C) profile
    bq25638_apply_default_liion_4p2v_2500mah(&bq);
}

void enable_usb_source_5v1(void) {
    // Configure 5.1V, 1.5A OTG and enable output immediately
    bq25638_configure_otg_profile(&bq, 5100, 1500);
}

void enable_wlc_source_9v6(void) {
    // Configure 9.6V, 2.1A OTG and enable
    bq25638_configure_otg_profile(&bq, 9600, 2100);
}

void go_low_power_idle(void) {
    // Keep VSYS >= 3.5V, set input High‑Z, disable charger/safety timer, leave WDT off
    bq25638_configure_ultra_low_power_idle(&bq, 3500, 1, BQ25638_Watchdog_Off);
}
```

## Quick Start (non‑STM32)
- Provide `BQ25638_I2cBus` callbacks (write_reg/read_reg) for your platform and call `bq25638_init`.
  - `write_reg(ctx, dev7, reg, data, len)` writes `len` bytes starting at `reg`.
  - `read_reg(ctx, dev7, reg, data, len)` reads `len` bytes starting at `reg`.
  - Set `ctx` to your driver context; it’s passed back to your callbacks.

## Core Concepts
- 16‑bit fields: The chip uses little‑endian 16‑bit config registers. The driver uses `read16_le`/`write16_le`/`update16_le` so fields spanning bytes are updated atomically and safely.
- Units: All setters/getters use mA/mV. Macros in `bq25638.h` define MIN/STEP/MAX per field.
- Validation: `bq25638_validate_registers` performs non‑destructive round‑trip checks.
- ADC: Configure via `bq25638_adc_set_enabled`/`bq25638_adc_configure`, read channels via `bq25638_adc_read_*`.
- OTG/Boost: Use `bq25638_set_boost_voltage_mv`, `bq25638_set_boost_current_limit_ma`, and `bq25638_set_otg_enabled`.

## Common APIs
```c
// Limits
bq25638_set_input_current_limit_ma(&bq, 3000);
bq25638_set_input_voltage_limit_mv(&bq, 4600); // VINDPM at 4.6 V
bq25638_set_charge_current_ma(&bq, 2500);   // 1C for 2500mAh
bq25638_set_termination_current_ma(&bq, 125);
bq25638_set_charge_voltage_mv(&bq, 4200);
bq25638_set_min_system_voltage_mv(&bq, 3500);

// OTG
bq25638_set_boost_voltage_mv(&bq, 5100);
bq25638_set_boost_current_limit_ma(&bq, 1500);
bq25638_get_boost_voltage_mv(&bq, &some_mv);
bq25638_get_boost_current_limit_ma(&bq, &some_ma);
bq25638_set_otg_enabled(&bq, 1);

// ADC telemetry (single‑shot example)
BQ25638_Telemetry t;
bq25638_read_power_telemetry(&bq, &t, delay_ms, NULL);

// Watchdog / Timers
bq25638_set_watchdog_period(&bq, BQ25638_Watchdog_80s);
bq25638_kick_watchdog(&bq);
bq25638_set_safety_timer_enabled(&bq, 1);
```

## Interrupts
- INT masks at 0x26..0x28: `bq25638_get_int_mask`, `bq25638_set_int_mask` (1 = masked/disabled).
- Wire INT pin to MCU and unmask desired events. Consult datasheet section 7.6 for bit definitions.
- In your EXTI ISR/handler: read/clear status to deassert INT.
```c
void EXTIx_IRQHandler(void)
{
    // ... HAL GPIO/EXTI boilerplate ...
    uint8_t s0, s1, f;
    (void)bq25638_read_all_status(&bq, &s0, &s1, &f); // also clears latched INTs
    // Optional: act on specific bits in s0/s1/f
}
```

### Symbolic masks: how to use
Symbolic masks are named constants for register bits/fields that make code readable and safer. This driver provides:

- `BQ25638_BIT(n)` to create a one-bit mask (e.g., `BQ25638_BIT(3)` is bit 3).
- Named field masks/positions for key status registers:
  - `0x20` Charger_Status_0: `BQ25638_R20_PG_STAT_Msk`, `BQ25638_R20_IINDPM_STAT_Msk`, `BQ25638_R20_VINDPM_STAT_Msk`, etc.
  - `0x21` System_Status: `BQ25638_R21_CHG_STAT_Msk`, `BQ25638_R21_VBUS_STAT_Msk`, `BQ25638_R21_ICO_STAT_Msk`.
  - `0x22` Fault_Status: `BQ25638_R22_TS_STAT_Msk`.

Example: decoding status/fault after an INT:
```c
uint8_t s0, s1, f;
bq25638_read_all_status(&bq, &s0, &s1, &f);

// Power-good (active when VBUS OK)
uint8_t pg = (s0 & BQ25638_R20_PG_STAT_Msk) ? 1 : 0;

// Charge state field (3 bits). See datasheet table for meanings.
uint8_t chg_code = (uint8_t)((s1 & BQ25638_R21_CHG_STAT_Msk) >> BQ25638_R21_CHG_STAT_Pos);

// VBUS state field (3 bits). See datasheet table for meanings.
uint8_t vbus_code = (uint8_t)((s1 & BQ25638_R21_VBUS_STAT_Msk) >> BQ25638_R21_VBUS_STAT_Pos);

// NTC/TS fault code (cold/cool/warm/hot) – see table
uint8_t ts_code = (uint8_t)((f & BQ25638_R22_TS_STAT_Msk) >> BQ25638_R22_TS_STAT_Pos);
```

INT masks (0x26–0x28) are chip-specific; once you select the exact events to route, build mask bytes with `BQ25638_BIT(n)` or full-byte hex and program them via:
```c
// Unmask all (enable all) during bring-up
bq25638_int_unmask_all(&bq);

// Or set all three mask bytes explicitly (1 = masked/disabled, 0 = unmasked)
bq25638_int_set_masks(&bq, /*mask0*/ 0xF0, /*mask1*/ 0x00, /*mask2*/ 0x7F);
```

## Temperature Helpers
- TDIE: `bq25638_convert_tdie_code_to_celsius(code, lsb_c_x100, offset_c, &c)` to map raw code to °C.
- TS: `bq25638_convert_ts_code_to_percent(code, code_cold, code_hot, &pct)` for a simple 0..100% mapping between two calibration points.

## Notes & Caveats
- Verify your board’s I2C 7‑bit address (commonly 0x6B). Some strapping options change it.
- STM32 HAL adapter: the public header forward‑declares `I2C_HandleTypeDef` to avoid a hard include; include your `stm32xx_hal.h` before this header in application code. A multi‑instance‑safe API `bq25638_bus_from_stm32_hal_ex` is provided.
- JEITA/NTC and BATFET helpers are implemented per datasheet sections noted inline; confirm against your silicon revision.

## License
MIT. See `LICENSE`.

## Sample `main.c` (STM32 + HAL)
```c
#include <stdint.h>
#include "stm32u0xx_hal.h"
#include "bq25638_stm32_hal.h"
#include "bq25638_helper_api.h"

// HAL handles (CubeMX usually generates these and their init functions)
I2C_HandleTypeDef hi2c1;

// Charger device object
static BQ25638_Device bq;

// Forward declarations (CubeMX usually generates these)
void SystemClock_Config(void);
static void MX_I2C1_Init(void);
static void Error_Handler(void);

static void delay_ms(void *ctx, uint32_t ms)
{
    (void)ctx;
    HAL_Delay(ms);
}

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_I2C1_Init();

    // Create an I2C bus from HAL and init the driver at 7-bit addr 0x6B
    bq25638_init_with_stm32_hal(&bq, &hi2c1, BQ25638_I2C_ADDR_DEFAULT, 50);

    // Optional sanity check: read part info (device/revision)
    uint8_t part_info = 0;
    if (bq25638_read_device_id(&bq, &part_info) != BQ25638_Status_Ok) {
        Error_Handler();
    }

    // Apply defaults for 4.2V Li-ion 2500 mAh (1C)
    if (bq25638_apply_default_liion_4p2v_2500mah(&bq) != BQ25638_Status_Ok) {
        Error_Handler();
    }

    // Optionally run ICO to optimize input current (polling for up to 1s)
    if (bq25638_start_ico_and_wait(&bq, 1000, 20, delay_ms, NULL) != BQ25638_Status_Ok) {
        // Non-fatal in many cases; continue
    }

    // Read a snapshot of power telemetry
    BQ25638_Telemetry t = {0};
    if (bq25638_read_power_telemetry(&bq, &t, delay_ms, NULL) != BQ25638_Status_Ok) {
        Error_Handler();
    }

    // Example: prepare 5.1 V OTG profile but do not enable until PD/DRP policy is ready
    if (bq25638_prepare_otg_profile_preset(&bq, BQ25638_OtgProfile_USB_5V1, 1500) != BQ25638_Status_Ok) {
        Error_Handler();
    }
    // ... perform USB-C PD/DRP negotiation here ...
    // Enable OTG output once allowed by policy
    (void)bq25638_set_otg_output_enable(&bq, 1);

    while (1) {
        // Periodically kick watchdog if enabled; gather telemetry as needed
        (void)bq25638_kick_watchdog(&bq);
        HAL_Delay(100);
    }
}

// Below are minimal stubs. In a real project, use CubeMX-generated versions.

void SystemClock_Config(void)
{
    // Configure clocks as needed for your board (CubeMX generated)
}

static void MX_I2C1_Init(void)
{
    // Configure I2C1 for 100/400/1000 kHz (CubeMX generated)
    hi2c1.Instance = I2C1;
    hi2c1.Init.Timing = 0x00707CBB; // Example for 100 kHz; adjust per clock tree
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0;
    hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK) {
        Error_Handler();
    }
    // Configure analog/digital filters if needed
    HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE);
}

static void Error_Handler(void)
{
    __disable_irq();
    while (1) { }
}
```

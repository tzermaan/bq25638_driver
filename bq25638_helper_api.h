/**
 * bq25638_helper_api.h
 *
 * Application-level convenience APIs for BQ25638.
 * These wrap the core driver into cohesive actions typical of power-bank use.
 *
 * Typical control flows:
 * 1) USB-OTG source (boost) enable
 *    - Call bq25638_configure_otg_profile(... 5000..5200 mV, 1500/2100/3200 mA),
 *      which sets boost voltage/current and enables OTG.
 * 2) Exit USB-OTG
 *    - Call bq25638_exit_otg_mode().
 * 3) Low-power idle
 *    - Call bq25638_configure_ultra_low_power_idle(...), which sets VSYS floor,
 *      disables charger and safety timer, optionally sets High-Z input, and sets WDT.
 * 4) Optimize input current before heavy charging
 *    - Call bq25638_start_ico_and_wait() to let the device tune IINLIM.
 * 5) Bring-up a charging profile
 *    - Fill BQ25638_ChargeProfile and call bq25638_apply_charge_profile().
 */

#ifndef BQ25638_HELPER_API_H
#define BQ25638_HELPER_API_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "bq25638.h"

// Configure OTG/boost output with desired voltage and current limit, and enable OTG.
// Units: boost_voltage_mv in millivolts (e.g., 5000..5200), boost_current_limit_ma in mA.
// Returns: Ok on success, I2cError on bus error, InvalidArgument if out-of-range.
BQ25638_Status bq25638_configure_otg_profile(const BQ25638_Device *device,
												 uint16_t boost_voltage_mv,
												 uint16_t boost_current_limit_ma);

// Configure an ultra-low-power idle profile for system rail operation.
// Effects: sets MIN_SYS_V (VSYS floor), optionally enables High-Z input, disables charger,
// disables safety timer, sets watchdog period (kicked once if enabled).
// Units: min_system_voltage_mv in mV.
BQ25638_Status bq25638_configure_ultra_low_power_idle(const BQ25638_Device *device,
													  uint16_t min_system_voltage_mv,
													  uint8_t enable_high_z_input,
													  BQ25638_Watchdog_Period watchdog_period);

// Start Input Current Optimizer (ICO) and wait until complete or timeout.
// Provide a delay function for portable polling between checks.
// Returns: Ok if done within timeout, Timeout on expiry, I2cError for comms errors.
BQ25638_Status bq25638_start_ico_and_wait(const BQ25638_Device *device,
											  uint32_t timeout_ms,
											  uint32_t poll_interval_ms,
											  void (*delay_ms)(void *ctx, uint32_t ms),
											  void *delay_ctx);

// Exit OTG/boost mode. Returns Ok on success.
BQ25638_Status bq25638_exit_otg_mode(const BQ25638_Device *device);

// Simple charging profile for quick bring-up. All units in mA/mV.
typedef struct {
	uint16_t input_current_limit_ma;
	uint16_t charge_current_ma;
	uint16_t termination_current_ma;
	uint16_t charge_voltage_mv;
	uint16_t min_system_voltage_mv;
	BQ25638_Watchdog_Period watchdog_period;
	uint8_t safety_timer_enabled;
} BQ25638_ChargeProfile;

// Apply the given charge profile to the device.
BQ25638_Status bq25638_apply_charge_profile(const BQ25638_Device *device,
											   const BQ25638_ChargeProfile *profile);

// Snapshot telemetry container. All units in mA/mV.
typedef struct {
	uint16_t vbus_mv;
	uint16_t vbat_mv;
	uint16_t vsys_mv;
	uint16_t ibus_ma;
	uint16_t ibat_ma;
} BQ25638_Telemetry;

// Read a snapshot of key telemetry using ADC single-shot. Requires delay for conversion.
// Returns: Ok on success; I2cError on bus error.
BQ25638_Status bq25638_read_power_telemetry(const BQ25638_Device *device,
											   BQ25638_Telemetry *out,
											   void (*delay_ms)(void *ctx, uint32_t ms),
											   void *delay_ctx);

// -----------------------------------------------------------------------------
// Defaults for a 4.2 V Li-ion, 2500 mAh pack (1C charge)
// These are reference defaults; adjust at runtime for adapter/thermal limits.
// -----------------------------------------------------------------------------

#define BQ25638_DEFAULT_VREG_MV               4200u   // 4.200 V chemistry
#define BQ25638_DEFAULT_MIN_SYS_V_MV          3500u   // VSYS floor 3.50 V
#define BQ25638_DEFAULT_2500MAH_1C_ICHG_MA    2500u   // 1C for 2500 mAh
#define BQ25638_DEFAULT_ITERM_MA              125u    // ~0.05C termination
#define BQ25638_DEFAULT_IINLIM_MA             3000u   // match adapter (example)

// Fill a profile with the above defaults (does not touch hardware)
void bq25638_get_default_liion_4p2v_2500mah_profile(BQ25638_ChargeProfile *out);

// Apply the default profile to hardware (does not enable charger)
BQ25638_Status bq25638_apply_default_liion_4p2v_2500mah(const BQ25638_Device *device);

// Preset OTG profiles for convenience
typedef enum {
    BQ25638_OtgProfile_USB_5V1,  // target ~5.1 V for USB-C sourcing
    BQ25638_OtgProfile_WLC_9V6   // target ~9.6 V for wireless TX front-end
} BQ25638_OtgProfile;

// Configure OTG/boost for a preset profile WITHOUT enabling output.
// Call bq25638_set_otg_output_enable() when PD/DRP negotiation is ready.
BQ25638_Status bq25638_prepare_otg_profile_preset(const BQ25638_Device *device,
													   BQ25638_OtgProfile profile,
													   uint16_t boost_current_limit_ma);

// Configure OTG/boost with explicit voltage/current WITHOUT enabling output.
BQ25638_Status bq25638_prepare_otg_profile_explicit(const BQ25638_Device *device,
													   uint16_t boost_voltage_mv,
													   uint16_t boost_current_limit_ma);

// Enable/disable OTG output separate from configuration (coordinate with USB-C PD/DRP policy)
BQ25638_Status bq25638_set_otg_output_enable(const BQ25638_Device *device, uint8_t enable);

#ifdef __cplusplus
}
#endif

#endif // BQ25638_HELPER_API_H



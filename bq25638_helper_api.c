#include "bq25638_helper_api.h"

/*
 * bq25638_configure_otg_profile
 * Program boost (OTG) voltage/current and enable output immediately.
 * Example:
 *   bq25638_configure_otg_profile(&bq, 5100, 1500); // 5.1 V, 1.5 A USB-C
 *   bq25638_configure_otg_profile(&bq, 9600, 2100); // 9.6 V, 2.1 A WLC
 */
BQ25638_Status bq25638_configure_otg_profile(const BQ25638_Device *device,
												 uint16_t boost_voltage_mv,
												 uint16_t boost_current_limit_ma)
{
	BQ25638_Status st;
	if (boost_voltage_mv < 3840u || boost_voltage_mv > 9600u) return BQ25638_Status_InvalidArgument;
	st = bq25638_set_boost_voltage_mv(device, boost_voltage_mv);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_boost_current_limit_ma(device, boost_current_limit_ma);
	if (st != BQ25638_Status_Ok) return st;
	return bq25638_set_otg_enabled(device, 1);
}

/*
 * bq25638_configure_ultra_low_power_idle
 * Enter a low-draw state while keeping VSYS above a floor.
 * Example:
 *   bq25638_configure_ultra_low_power_idle(&bq, 3500, 1, BQ25638_Watchdog_Off);
 */
BQ25638_Status bq25638_configure_ultra_low_power_idle(const BQ25638_Device *device,
															  uint16_t min_system_voltage_mv,
															  uint8_t enable_high_z_input,
															  BQ25638_Watchdog_Period watchdog_period)
{
	BQ25638_Status st;
	st = bq25638_set_min_system_voltage_mv(device, min_system_voltage_mv);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_charger_enable(device, 0);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_safety_timer_enabled(device, 0);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_high_impedance_mode(device, enable_high_z_input ? 1 : 0);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_watchdog_period(device, watchdog_period);
	if (st != BQ25638_Status_Ok) return st;
	if (watchdog_period != BQ25638_Watchdog_Off) {
		st = bq25638_kick_watchdog(device);
		if (st != BQ25638_Status_Ok) return st;
	}
	return BQ25638_Status_Ok;
}

/*
 * bq25638_start_ico_and_wait
 * Run Input Current Optimizer and block until completion/timeout.
 * Example:
 *   bq25638_start_ico_and_wait(&bq, 1000, 20, delay_ms, NULL);
 */
BQ25638_Status bq25638_start_ico_and_wait(const BQ25638_Device *device,
											  uint32_t timeout_ms,
											  uint32_t poll_interval_ms,
											  void (*delay_ms)(void *ctx, uint32_t ms),
											  void *delay_ctx)
{
	BQ25638_Status st = bq25638_start_ico(device);
	if (st != BQ25638_Status_Ok) return st;
	uint32_t waited = 0;
	for (;;) {
		uint8_t done = 0;
		st = bq25638_is_ico_done(device, &done);
		if (st != BQ25638_Status_Ok) return st;
		if (done) return BQ25638_Status_Ok;
		if (waited >= timeout_ms) return BQ25638_Status_Timeout;
		if (delay_ms) delay_ms(delay_ctx, poll_interval_ms);
		waited += poll_interval_ms;
	}
}

BQ25638_Status bq25638_exit_otg_mode(const BQ25638_Device *device)
{
	return bq25638_set_otg_enabled(device, 0);
}

/*
 * bq25638_apply_charge_profile
 * Configure charger limits for a battery/application.
 * Example:
 *   BQ25638_ChargeProfile prof = { 1500, 2000, 100, 4200, 3500, BQ25638_Watchdog_80s, 1 };
 *   bq25638_apply_charge_profile(&bq, &prof);
 */
BQ25638_Status bq25638_apply_charge_profile(const BQ25638_Device *device,
											   const BQ25638_ChargeProfile *profile)
{
	if (!profile) return BQ25638_Status_InvalidArgument;
	BQ25638_Status st;
	st = bq25638_set_input_current_limit_ma(device, profile->input_current_limit_ma);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_charge_current_ma(device, profile->charge_current_ma);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_termination_current_ma(device, profile->termination_current_ma);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_charge_voltage_mv(device, profile->charge_voltage_mv);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_min_system_voltage_mv(device, profile->min_system_voltage_mv);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_watchdog_period(device, profile->watchdog_period);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_set_safety_timer_enabled(device, profile->safety_timer_enabled ? 1 : 0);
	if (st != BQ25638_Status_Ok) return st;
	return BQ25638_Status_Ok;
}

/*
 * bq25638_read_power_telemetry
 * Single-shot ADC read of VBUS/VBAT/VSYS/IBUS/IBAT.
 * Example:
 *   BQ25638_Telemetry t; bq25638_read_power_telemetry(&bq, &t, delay_ms, NULL);
 */
BQ25638_Status bq25638_read_power_telemetry(const BQ25638_Device *device,
											   BQ25638_Telemetry *out,
											   void (*delay_ms)(void *ctx, uint32_t ms),
											   void *delay_ctx)
{
	if (!out) return BQ25638_Status_InvalidArgument;
	BQ25638_Status st;
	st = bq25638_adc_set_enabled(device, 1, 0);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_adc_start_single(device);
	if (st != BQ25638_Status_Ok) return st;
	if (delay_ms) delay_ms(delay_ctx, 5);
	st = bq25638_adc_read_vbus_mv(device, &out->vbus_mv);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_adc_read_vbat_mv(device, &out->vbat_mv);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_adc_read_vsys_mv(device, &out->vsys_mv);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_adc_read_ibus_ma(device, &out->ibus_ma);
	if (st != BQ25638_Status_Ok) return st;
	st = bq25638_adc_read_ibat_ma(device, &out->ibat_ma);
	if (st != BQ25638_Status_Ok) return st;
	return BQ25638_Status_Ok;
}

// New OTG preparation helpers (configure but do not enable)
/*
 * bq25638_prepare_otg_profile_preset
 * Program a preset OTG voltage (5.1 V or 9.6 V) and current limit without enabling.
 * Example:
 *   bq25638_prepare_otg_profile_preset(&bq, BQ25638_OtgProfile_WLC_9V6, 2100);
 */
BQ25638_Status bq25638_prepare_otg_profile_preset(const BQ25638_Device *device,
													   BQ25638_OtgProfile profile,
													   uint16_t boost_current_limit_ma)
{
	uint16_t v_mv = 5100;
	if (profile == BQ25638_OtgProfile_WLC_9V6) v_mv = 9600;
	BQ25638_Status st = bq25638_set_boost_voltage_mv(device, v_mv);
	if (st != BQ25638_Status_Ok) return st;
	return bq25638_set_boost_current_limit_ma(device, boost_current_limit_ma);
}

/*
 * bq25638_prepare_otg_profile_explicit
 * Program an explicit OTG voltage/current without enabling.
 */
BQ25638_Status bq25638_prepare_otg_profile_explicit(const BQ25638_Device *device,
													   uint16_t boost_voltage_mv,
													   uint16_t boost_current_limit_ma)
{
	if (boost_voltage_mv < 3840u || boost_voltage_mv > 9600u) return BQ25638_Status_InvalidArgument;
	BQ25638_Status st = bq25638_set_boost_voltage_mv(device, boost_voltage_mv);
	if (st != BQ25638_Status_Ok) return st;
	return bq25638_set_boost_current_limit_ma(device, boost_current_limit_ma);
}

/*
 * bq25638_set_otg_output_enable
 * Gate OTG output on/off independent of configured voltage/current to coordinate with PD/DRP.
 * Example:
 *   bq25638_set_otg_output_enable(&bq, 1);
 *   bq25638_set_otg_output_enable(&bq, 0);
 */
BQ25638_Status bq25638_set_otg_output_enable(const BQ25638_Device *device, uint8_t enable)
{
	return bq25638_set_otg_enabled(device, enable ? 1 : 0);
}

/*
 * Default profile helpers for 4.2 V Li-ion, 2500 mAh at 1C
 * These are reference defaults; adjust to your adapter and thermal limits.
 */
void bq25638_get_default_liion_4p2v_2500mah_profile(BQ25638_ChargeProfile *out)
{
	if (!out) return;
	out->input_current_limit_ma = BQ25638_DEFAULT_IINLIM_MA;   // e.g., 3.0 A adapter
	out->charge_current_ma = BQ25638_DEFAULT_2500MAH_1C_ICHG_MA; // 2.5 A (1C)
	out->termination_current_ma = BQ25638_DEFAULT_ITERM_MA;    // 125 mA
	out->charge_voltage_mv = BQ25638_DEFAULT_VREG_MV;          // 4.200 V
	out->min_system_voltage_mv = BQ25638_DEFAULT_MIN_SYS_V_MV; // 3.50 V
	out->watchdog_period = BQ25638_Watchdog_80s;               // example
	out->safety_timer_enabled = 1;
}

BQ25638_Status bq25638_apply_default_liion_4p2v_2500mah(const BQ25638_Device *device)
{
	BQ25638_ChargeProfile prof;
	bq25638_get_default_liion_4p2v_2500mah_profile(&prof);
	return bq25638_apply_charge_profile(device, &prof);
}



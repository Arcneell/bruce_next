#include "pmic.h"


bool hal_pmic_init(const DevicePmic &cfg, uint16_t input_current_limit_ma) {
    (void)cfg;
    (void)input_current_limit_ma;
    return false;
}

bool hal_pmic_init_via_callbacks(
    uint8_t address, PmicI2cFptr readReg, PmicI2cFptr writeReg, uint16_t input_current_limit_ma
) {
    (void)address;
    (void)readReg;
    (void)writeReg;
    (void)input_current_limit_ma;
    return false;
}

void hal_pmic_shutdown() {
}

int hal_pmic_get_input_current_limit_ma() {
    return -1;
}

int hal_pmic_get_charger_constant_curr_ma() {
    return -1;
}

int hal_pmic_get_system_voltage_mv() {
    return -1;
}

int hal_pmic_get_ntc_percent() {
    return -1;
}

void hal_pmic_enable_otg() {
}

void hal_pmic_disable_otg() {
}

bool hal_pmic_is_charging() {
    return false;
}

bool hal_pmic_is_charge_done() {
    return false;
}

int hal_pmic_get_batt_voltage_mv() {
    return -1;
}

void hal_pmic_disable_bat_load() {
}

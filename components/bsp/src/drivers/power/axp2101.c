#include "axp2101.h"

#include <stdlib.h>
#include <string.h>

#include "esp_check.h"

#define TAG "axp2101"

#define AXP2101_I2C_TIMEOUT_MS 1000

#define AXP2101_CHIP_ID 0x4A

#define AXP2101_STATUS1 0x00
#define AXP2101_STATUS2 0x01
#define AXP2101_IC_TYPE 0x03
#define AXP2101_PMU_COMMON_CONFIG 0x10
#define AXP2101_CHARGER_GAUGE_CTRL 0x18
#define AXP2101_ADC_CHANNEL_CTRL 0x30
#define AXP2101_ADC_DATA0 0x34
#define AXP2101_INTEN1 0x40
#define AXP2101_INTEN2 0x41
#define AXP2101_INTEN3 0x42
#define AXP2101_INTSTS1 0x48
#define AXP2101_INTSTS2 0x49
#define AXP2101_INTSTS3 0x4A
#define AXP2101_TS_PIN_CTRL 0x50
#define AXP2101_BAT_PERCENT_DATA 0xA4

#define AXP2101_INT2_VBUS_INSERT 0x80
#define AXP2101_INT2_VBUS_REMOVE 0x40
#define AXP2101_INT2_BAT_INSERT 0x20
#define AXP2101_INT2_BAT_REMOVE 0x10
#define AXP2101_INT2_PKEY_SHORT 0x08
#define AXP2101_INT2_PKEY_LONG 0x04
#define AXP2101_INT3_CHARGE_DONE 0x10
#define AXP2101_INT3_CHARGE_START 0x08

// The IRQ sources the event mask actually maps. Everything else is
// explicitly disabled in axp2101_enable_irqs().
#define AXP2101_INT2_MAPPED (AXP2101_INT2_VBUS_INSERT | AXP2101_INT2_VBUS_REMOVE | AXP2101_INT2_BAT_INSERT | \
                             AXP2101_INT2_BAT_REMOVE | AXP2101_INT2_PKEY_SHORT | AXP2101_INT2_PKEY_LONG)
#define AXP2101_INT3_MAPPED (AXP2101_INT3_CHARGE_DONE | AXP2101_INT3_CHARGE_START)

#define AXP2101_GAUGE_ENABLE BIT3
#define AXP2101_SOFT_PWROFF BIT0
#define AXP2101_SOFT_RESTART BIT1

#define AXP2101_ADC_BATT_EN BIT0
#define AXP2101_ADC_TS_EN BIT1
#define AXP2101_ADC_VBUS_EN BIT2
#define AXP2101_ADC_SYS_EN BIT3
#define AXP2101_ADC_TEMP_EN BIT4

struct axp2101_t {
    i2c_master_dev_handle_t dev;
};

static esp_err_t read_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *value_out)
{
    return i2c_master_transmit_receive(dev, &reg, sizeof(reg), value_out, sizeof(*value_out), AXP2101_I2C_TIMEOUT_MS);
}

static esp_err_t write_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value)
{
    const uint8_t payload[2] = {reg, value};
    return i2c_master_transmit(dev, payload, sizeof(payload), AXP2101_I2C_TIMEOUT_MS);
}

static esp_err_t update_reg(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t mask, uint8_t value)
{
    uint8_t old_value = 0;
    ESP_RETURN_ON_ERROR(read_reg(dev, reg, &old_value), TAG, "read reg 0x%02x failed", reg);
    const uint8_t new_value = (old_value & (uint8_t)~mask) | (value & mask);
    return write_reg(dev, reg, new_value);
}

static esp_err_t read_h6l8(i2c_master_dev_handle_t dev, uint8_t high_reg, uint16_t *value_out)
{
    uint8_t buf[2] = {0};
    ESP_RETURN_ON_ERROR(read_reg(dev, high_reg, &buf[0]), TAG, "read high reg failed");
    ESP_RETURN_ON_ERROR(read_reg(dev, high_reg + 1, &buf[1]), TAG, "read low reg failed");
    *value_out = (uint16_t)(((buf[0] & 0x3F) << 8) | buf[1]);
    return ESP_OK;
}

static esp_err_t read_h5l8(i2c_master_dev_handle_t dev, uint8_t high_reg, uint16_t *value_out)
{
    uint8_t buf[2] = {0};
    ESP_RETURN_ON_ERROR(read_reg(dev, high_reg, &buf[0]), TAG, "read high reg failed");
    ESP_RETURN_ON_ERROR(read_reg(dev, high_reg + 1, &buf[1]), TAG, "read low reg failed");
    *value_out = (uint16_t)(((buf[0] & 0x1F) << 8) | buf[1]);
    return ESP_OK;
}

// TJ range from datasheet 5.1. Anything outside it cannot be a real
// temperature, so it means the reading is not valid yet.
#define AXP2101_TEMP_MIN_C (-40.0f)
#define AXP2101_TEMP_MAX_C (125.0f)

// raw == 0 means this channel has not completed its first conversion yet:
// reading right after open() returns 0, and the formula maps 0 to 385.7 C,
// far past the chip's physical limit, so it has to be treated as invalid.
static bool convert_temp_c(uint16_t raw, float *temp_out)
{
    if (raw == 0) {
        return false;
    }
    const float t = 22.0f + (7274.0f - (float)raw) / 20.0f;
    if (t < AXP2101_TEMP_MIN_C || t > AXP2101_TEMP_MAX_C) {
        return false;
    }
    *temp_out = t;
    return true;
}

static axp2101_power_state_t decode_power_state(uint8_t status2)
{
    switch (status2 >> 5) {
    case 0:
        return AXP2101_POWER_STATE_STANDBY;
    case 1:
        return AXP2101_POWER_STATE_CHARGING;
    case 2:
        return AXP2101_POWER_STATE_DISCHARGING;
    default:
        return AXP2101_POWER_STATE_UNKNOWN;
    }
}

static axp2101_charge_state_t decode_charge_state(uint8_t status2)
{
    switch (status2 & 0x07) {
    case 0:
        return AXP2101_CHARGE_STATE_TRICKLE;
    case 1:
        return AXP2101_CHARGE_STATE_PRECHARGE;
    case 2:
        return AXP2101_CHARGE_STATE_CONSTANT_CURRENT;
    case 3:
        return AXP2101_CHARGE_STATE_CONSTANT_VOLTAGE;
    case 4:
        return AXP2101_CHARGE_STATE_DONE;
    case 5:
        return AXP2101_CHARGE_STATE_NOT_CHARGING;
    default:
        return AXP2101_CHARGE_STATE_UNKNOWN;
    }
}

esp_err_t axp2101_open(const axp2101_config_t *cfg, axp2101_handle_t *handle_out)
{
    ESP_RETURN_ON_FALSE(cfg != NULL, ESP_ERR_INVALID_ARG, TAG, "cfg is null");
    ESP_RETURN_ON_FALSE(cfg->dev != NULL, ESP_ERR_INVALID_ARG, TAG, "dev is null");
    ESP_RETURN_ON_FALSE(handle_out != NULL, ESP_ERR_INVALID_ARG, TAG, "handle_out is null");

    uint8_t chip_id = 0;
    ESP_RETURN_ON_ERROR(read_reg(cfg->dev, AXP2101_IC_TYPE, &chip_id), TAG, "read chip id failed");
    ESP_RETURN_ON_FALSE(chip_id == AXP2101_CHIP_ID, ESP_ERR_NOT_FOUND, TAG, "unexpected chip id 0x%02x", chip_id);

    struct axp2101_t *handle = calloc(1, sizeof(*handle));
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_NO_MEM, TAG, "no memory");
    handle->dev = cfg->dev;
    *handle_out = handle;
    return ESP_OK;
}

esp_err_t axp2101_close(axp2101_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    free(handle);
    return ESP_OK;
}

esp_err_t axp2101_enable_adc(axp2101_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    const uint8_t mask = AXP2101_ADC_BATT_EN | AXP2101_ADC_VBUS_EN | AXP2101_ADC_SYS_EN | AXP2101_ADC_TEMP_EN;
    return update_reg(handle->dev, AXP2101_ADC_CHANNEL_CTRL, mask, mask);
}

esp_err_t axp2101_disable_ts_adc(axp2101_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    return update_reg(handle->dev, AXP2101_ADC_CHANNEL_CTRL, AXP2101_ADC_TS_EN, 0);
}

esp_err_t axp2101_enable_gauge(axp2101_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    // REG18H[3] is on by default, but write it explicitly rather than relying
    // on the EFUSE/reset default.
    return update_reg(handle->dev, AXP2101_CHARGER_GAUGE_CTRL, AXP2101_GAUGE_ENABLE, AXP2101_GAUGE_ENABLE);
}

esp_err_t axp2101_enable_irqs(axp2101_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    // REG40H..42H default to all-enabled. Narrow them down to the sources the
    // event mask maps, so unmapped ones (gauge SOC, battery temperature, PWRON
    // edges) cannot pull AXP_IRQ low behind the caller's back.
    ESP_RETURN_ON_ERROR(update_reg(handle->dev, AXP2101_INTEN1, 0xFF, 0x00), TAG, "disable int1 failed");
    ESP_RETURN_ON_ERROR(update_reg(handle->dev, AXP2101_INTEN2, 0xFF, AXP2101_INT2_MAPPED), TAG, "enable int2 failed");
    ESP_RETURN_ON_ERROR(update_reg(handle->dev, AXP2101_INTEN3, 0xFF, AXP2101_INT3_MAPPED), TAG, "enable int3 failed");
    for (uint8_t reg = AXP2101_INTSTS1; reg <= AXP2101_INTSTS3; ++reg) {
        ESP_RETURN_ON_ERROR(write_reg(handle->dev, reg, 0xFF), TAG, "clear irq failed");
    }
    return ESP_OK;
}

esp_err_t axp2101_get_status(axp2101_handle_t handle, axp2101_status_t *status_out)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    ESP_RETURN_ON_FALSE(status_out != NULL, ESP_ERR_INVALID_ARG, TAG, "status_out is null");

    uint8_t status1 = 0;
    uint8_t status2 = 0;
    ESP_RETURN_ON_ERROR(read_reg(handle->dev, AXP2101_STATUS1, &status1), TAG, "read status1 failed");
    ESP_RETURN_ON_ERROR(read_reg(handle->dev, AXP2101_STATUS2, &status2), TAG, "read status2 failed");

    axp2101_status_t st = {0};
    st.supply.vbus_good = (status1 & BIT5) != 0;
    st.battery.present = (status1 & BIT3) != 0;
    st.charger.power_state = decode_power_state(status2);
    st.charger.charge_state = decode_charge_state(status2);

    st.battery.percent = -1;
    st.battery.voltage_mv = -1;
    st.supply.vbus_voltage_mv = -1;
    st.supply.system_voltage_mv = -1;

    uint16_t raw = 0;
    uint8_t percent = 0;
    ESP_RETURN_ON_ERROR(read_reg(handle->dev, AXP2101_BAT_PERCENT_DATA, &percent), TAG, "read battery percent failed");
    if (st.battery.present) {
        ESP_RETURN_ON_ERROR(read_h5l8(handle->dev, AXP2101_ADC_DATA0, &raw), TAG, "read battery voltage failed");
        st.battery.voltage_mv = raw;
        st.battery.percent = percent <= 100 ? percent : -1;
    }

    if (st.supply.vbus_good) {
        ESP_RETURN_ON_ERROR(read_h6l8(handle->dev, AXP2101_ADC_DATA0 + 4, &raw), TAG, "read vbus voltage failed");
        st.supply.vbus_voltage_mv = raw;
    }

    ESP_RETURN_ON_ERROR(read_h6l8(handle->dev, AXP2101_ADC_DATA0 + 6, &raw), TAG, "read system voltage failed");
    st.supply.system_voltage_mv = raw;

    ESP_RETURN_ON_ERROR(read_h6l8(handle->dev, AXP2101_ADC_DATA0 + 8, &raw), TAG, "read temperature failed");
    st.temperature.valid = convert_temp_c(raw, &st.temperature.celsius);
    if (!st.temperature.valid) {
        st.temperature.celsius = -1.0f;
    }

    *status_out = st;
    return ESP_OK;
}

esp_err_t axp2101_get_events(axp2101_handle_t handle, axp2101_event_t *events_out, bool clear)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");
    ESP_RETURN_ON_FALSE(events_out != NULL, ESP_ERR_INVALID_ARG, TAG, "events_out is null");

    uint8_t intsts[3] = {0};
    for (uint8_t reg = AXP2101_INTSTS1; reg <= AXP2101_INTSTS3; ++reg) {
        ESP_RETURN_ON_ERROR(read_reg(handle->dev, reg, &intsts[reg - AXP2101_INTSTS1]), TAG, "read intsts failed");
    }
    const uint8_t int2 = intsts[AXP2101_INTSTS2 - AXP2101_INTSTS1];
    const uint8_t int3 = intsts[AXP2101_INTSTS3 - AXP2101_INTSTS1];

    axp2101_event_t events = AXP2101_EVENT_NONE;
    if (int2 & AXP2101_INT2_VBUS_INSERT) {
        events |= AXP2101_EVENT_VBUS_INSERT;
    }
    if (int2 & AXP2101_INT2_VBUS_REMOVE) {
        events |= AXP2101_EVENT_VBUS_REMOVE;
    }
    if (int2 & AXP2101_INT2_BAT_INSERT) {
        events |= AXP2101_EVENT_BATTERY_INSERT;
    }
    if (int2 & AXP2101_INT2_BAT_REMOVE) {
        events |= AXP2101_EVENT_BATTERY_REMOVE;
    }
    if (int2 & AXP2101_INT2_PKEY_SHORT) {
        events |= AXP2101_EVENT_POWER_KEY_SHORT;
    }
    if (int2 & AXP2101_INT2_PKEY_LONG) {
        events |= AXP2101_EVENT_POWER_KEY_LONG;
    }
    if (int3 & AXP2101_INT3_CHARGE_START) {
        events |= AXP2101_EVENT_CHARGE_START;
    }
    if (int3 & AXP2101_INT3_CHARGE_DONE) {
        events |= AXP2101_EVENT_CHARGE_DONE;
    }

    if (clear) {
        // RW1C: write back exactly the bits this snapshot read, so only the
        // latches already handed to the caller are consumed. Anything set
        // after the snapshot stays pending instead of being swallowed by a
        // blanket 0xFF.
        for (uint8_t reg = AXP2101_INTSTS1; reg <= AXP2101_INTSTS3; ++reg) {
            ESP_RETURN_ON_ERROR(write_reg(handle->dev, reg, intsts[reg - AXP2101_INTSTS1]), TAG, "clear intsts failed");
        }
    }

    *events_out = events;
    return ESP_OK;
}

esp_err_t axp2101_power_off(axp2101_handle_t handle)
{
    ESP_RETURN_ON_FALSE(handle != NULL, ESP_ERR_INVALID_ARG, TAG, "handle is null");

    // REG10H bit1 (Restart) and bit0 (Soft PWROFF) are both RWAC: writing 1
    // triggers the action and the hardware clears the bit afterwards. Clear
    // bit1 explicitly before writing back, otherwise a stale Restart bit goes
    // out along with the power-off and the chip both restarts and shuts down.
    uint8_t value = 0;
    ESP_RETURN_ON_ERROR(read_reg(handle->dev, AXP2101_PMU_COMMON_CONFIG, &value),
                        TAG, "read pmu config failed");
    value &= (uint8_t)~(AXP2101_SOFT_RESTART | AXP2101_SOFT_PWROFF);
    value |= AXP2101_SOFT_PWROFF;
    // On success the PMU cuts VCC3V3 and the other rails, so this function may
    // never return.
    return write_reg(handle->dev, AXP2101_PMU_COMMON_CONFIG, value);
}

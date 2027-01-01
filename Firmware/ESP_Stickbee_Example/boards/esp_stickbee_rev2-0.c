#include <esp_stickbee_rev2-0.h>
#include <sht4x.h>
#include <opt3001.h>
#include <esp_err.h>
#include <driver/gpio.h>
#include <esp_adc.h>
#include <esp_check.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>


static const char *TAG = "esp_stickbee_rev2-0.c";


adc_oneshot_unit_handle_t bat_adc_handle;
adc_oneshot_unit_init_cfg_t bat_adc_init_config = {
    .unit_id = BAT_ADC,
};
adc_oneshot_chan_cfg_t bat_adc_config = {
    .bitwidth = ADC_BITWIDTH_DEFAULT,
    .atten = BAT_ADC_ATTEN,
};
adc_cali_handle_t bat_adc_cali_handle = NULL;


i2c_master_bus_config_t i2c_bus_config = {
    .clk_source = I2C_CLK_SRC_DEFAULT,
    .i2c_port = I2C_PORT,
    .scl_io_num = I2C_SCL,
    .sda_io_num = I2C_SDA,
    .glitch_ignore_cnt = 7,
    .flags.enable_internal_pullup = true,
};
i2c_master_bus_handle_t i2c_bus_handle = NULL;


i2c_master_dev_handle_t sht4x_dev_handle = NULL;
sht4x_settings_t sht4x_settings;
i2c_device_config_t sht4x_dev_cfg = {
    .dev_addr_length = I2C_ADDR_BIT_LEN_7,
    .device_address = SHT4X_ADDR,
    .scl_speed_hz = 100000,
    .flags.disable_ack_check = false,
};


i2c_master_dev_handle_t opt3001_dev_handle = NULL;
opt3001_settings_t opt3001_settings;
i2c_device_config_t opt3001_dev_cfg = {
    .dev_addr_length = I2C_ADDR_BIT_LEN_7,
    .device_address = OPT3001_ADDR,
    .scl_speed_hz = 100000,
    .flags.disable_ack_check = false,
};


bool init_i2c_sensors() {
    // If I2C bus is already initialized and can't be deinitialized
    if (i2c_bus_handle != NULL && !deinit_i2c_sensors()) {
        return false;
    }

    // Reset I2C bus pins
    gpio_reset_pin(I2C_SCL);
    gpio_reset_pin(I2C_SDA);

    // Initialize I2C bus
    esp_err_t err = i2c_new_master_bus(&i2c_bus_config, &i2c_bus_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2C bus creation failed: %s", esp_err_to_name(err));
        return false;
    }

    // Add sht4x to I2C bus driver
    err = i2c_master_bus_add_device(i2c_bus_handle, &sht4x_dev_cfg, &sht4x_dev_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SHT4X registration failed: %s", esp_err_to_name(err));
        sht4x_dev_handle = NULL;
    }
    sht4x_settings.device_handle = sht4x_dev_handle;    // Update device handle
    sht4x_settings.configuration = SHT4X_CONFIG_HIGH_REPEATABILITY;

    // Add OPT3001 to I2C bus driver
    err = i2c_master_bus_add_device(i2c_bus_handle, &opt3001_dev_cfg, &opt3001_dev_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OPT3001 registration failed: %s", esp_err_to_name(err));
        opt3001_dev_handle = NULL;
    }
    opt3001_settings.device_handle = opt3001_dev_handle;    // Update device handle
    opt3001_settings.configuration = OPT3001_CONFIG_AUTO_FULLSCALE_RANGE_MASK | OPT3001_CONFIG_CONVERSION_TIME_100MS_MASK | 
                                        OPT3001_CONFIG_CONV_MODE_SINGLESHOT_MASK | OPT3001_CONFIG_LATCH_LATCHED_MASK;

    return true;
}


bool deinit_i2c_sensors() {
    bool return_val = true;

    // Delete I2C bus and reset pins
    if (sht4x_dev_handle != NULL) {
        esp_err_t err = i2c_master_bus_rm_device(sht4x_dev_handle);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to remove SHT4X: %s", esp_err_to_name(err));
            return_val = false;
        }
        else {
            sht4x_dev_handle = NULL;
            sht4x_settings.device_handle = NULL;
        }
    }

    if (opt3001_dev_handle != NULL) {
        esp_err_t err = i2c_master_bus_rm_device(opt3001_dev_handle);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to remove OPT3001: %s", esp_err_to_name(err));
            return_val = false;
        }
        else {
            opt3001_dev_handle = NULL;
            opt3001_settings.device_handle = NULL;
        }
    }
    
    // Only try deleting the bus if the devices were successful in deleting
    if (return_val == true && i2c_bus_handle != NULL) {
        esp_err_t err = i2c_del_master_bus(i2c_bus_handle);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Failed to delete I2C bus: %s", esp_err_to_name(err));
            return_val = false;
        }
        else {
            i2c_bus_handle = NULL;
            gpio_reset_pin(I2C_SCL);
            gpio_reset_pin(I2C_SDA);
        }
    }

    return return_val;
}


bool sht4x_read_temperature_and_humidity(float *temperature_out, float *humidity_out) {
    esp_err_t err = SHT4X_Read_Vals(&sht4x_settings, temperature_out, humidity_out);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SHT4X read failed: %s", esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "TEMPERATURE: %.2f°C", *temperature_out);
    ESP_LOGI(TAG, "HUMIDITY: %.2f%%", *humidity_out);

    // Skip first sample due to 1 second startup timeout
    static bool first_sample = true;    // static keeps lifetime across fn calls

    if (!first_sample) {
        float heated_temp, heated_rh;
        err = SHT4X_Heater_Pulse(&sht4x_settings, SHT4X_HEATER_200MW_1S, &heated_temp, &heated_rh);

        if (err != ESP_OK) {
            ESP_LOGW(TAG, "SHT4X heater pulse failed or skipped: %s", esp_err_to_name(err));
        }
    }

    first_sample = false;
    return true;
}


bool opt3001_read_illuminance(float *illuminance_out) {
    // Check for null pointers
    if (illuminance_out == NULL || opt3001_settings.device_handle == NULL) {
        ESP_LOGE(TAG, "opt3001_read_illuminance() NULL pointer");
        return false;
    }

    // Write configuration to trigger single shot conversion
    if (OPT3001_Write_Configuration(&opt3001_settings) != ESP_OK) {
        ESP_LOGE(TAG, "Error writing OPT3001 configuration");
        return false;
    }

    if (OPT3001_Read_Lux(&opt3001_settings, illuminance_out) == ESP_OK) {
        ESP_LOGI(TAG, "LUX: %.2f", *illuminance_out);
    }
    else {
        ESP_LOGE(TAG, "Error reading from OPT3001");
        return false;
    }

    return true;
}


static esp_err_t adc_init(void) {
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&bat_adc_init_config, &bat_adc_handle), TAG, "Failed to create ADC handle");
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(bat_adc_handle, BAT_ADC_CH, &bat_adc_config), TAG, "Failed to config ADC channel");

    return adc_calibration_init(BAT_ADC, BAT_ADC_CH, BAT_ADC_ATTEN, &bat_adc_cali_handle) ? ESP_OK : ESP_FAIL;
}

bool adc_read_battery_voltage(int *battery_mv_out) {
    // Check for null pointers
    if (battery_mv_out == NULL) {
        ESP_LOGE(TAG, "adc_read_battery_voltage() NULL pointer");
        return false;
    }

    bool return_value = false;
    int adc_raw = 0;

    // Enable voltage divider
    gpio_set_direction(BAT_ADC_EN_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(BAT_ADC_EN_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(ADC_DELAY_MS));

    // Try initializing and deinitializing ADC before each sample (hoping to fix constant 4081 issue)
    if (adc_init() != ESP_OK) {
        ESP_LOGE(TAG, "Error initializing ADC");
    }
    // Read ADC
    else if(adc_oneshot_read(bat_adc_handle, BAT_ADC_CH, &adc_raw) != ESP_OK) {
        ESP_LOGE(TAG, "Error reading battery ADC");
    }
    // Convert value to voltage
    else if (adc_cali_raw_to_voltage(bat_adc_cali_handle, adc_raw, battery_mv_out) != ESP_OK) {
        ESP_LOGE(TAG, "Error converting battery ADC value");
    }
    else {
        *battery_mv_out = (int)((float)*battery_mv_out * BAT_ADC_MULTIPLIER);
        ESP_LOGD(TAG, "ADC value: %d", adc_raw);
        ESP_LOGI(TAG, "Battery ADC voltage: %d", *battery_mv_out);
        return_value = true;
    }

    // Disable voltage divider pin and deinit
    gpio_set_direction(BAT_ADC_EN_GPIO, GPIO_MODE_DISABLE);

    if (bat_adc_cali_handle != NULL) {
        adc_calibration_deinit(bat_adc_cali_handle);
        bat_adc_cali_handle = NULL;
    }

    if (bat_adc_handle != NULL) {
        esp_err_t err = adc_oneshot_del_unit(bat_adc_handle);
        if (err == ESP_OK) {
            bat_adc_handle = NULL;
        } else {
            ESP_LOGE(TAG, "Failed to delete ADC unit: %s", esp_err_to_name(err));
            return_value = false;
        }
    }

    return return_value;
}

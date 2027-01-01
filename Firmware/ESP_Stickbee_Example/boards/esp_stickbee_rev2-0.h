#pragma once

#include <stdbool.h>


// GPIO assignments
#define PIR_GPIO            GPIO_NUM_10
#define LEDP_GPIO           GPIO_NUM_11
#define LED0_GPIO           GPIO_NUM_25
#define LED1_GPIO           GPIO_NUM_12
#define IDENTIFY_LED_GPIO   LED0_GPIO
#define NETWORK_LED_GPIO    LED1_GPIO
#define BUTT0_GPIO          GPIO_NUM_9
#define BAT_ADC_EN_GPIO     GPIO_NUM_22

// I2C stuff for SHT4X and OPT3001
#define I2C_SCL             GPIO_NUM_2
#define I2C_SDA             GPIO_NUM_3
#define I2C_PORT            I2C_NUM_0
#define SHT4X_ADDR          0x44
#define OPT3001_ADDR        0x45

// ADC configuration
#define BAT_ADC             ADC_UNIT_1
#define BAT_ADC_CH          ADC_CHANNEL_3   
#define BAT_ADC_ATTEN       ADC_ATTEN_DB_6  // No attenuation needed if using AA battery and 1/2 voltage divider
#define BAT_ADC_MULTIPLIER  2               // Account for voltage divider here
#define ADC_DELAY_MS        0               // Might be needed if using cap on ADC pin


bool init_i2c_sensors();
bool deinit_i2c_sensors();
bool sht4x_read_temperature_and_humidity(float *temperature_out, float *humidity_out);
bool opt3001_read_illuminance(float *illuminance_out);
bool adc_read_battery_voltage(int *battery_mv_out);

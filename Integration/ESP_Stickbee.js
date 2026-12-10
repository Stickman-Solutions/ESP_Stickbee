const {
  identify, temperature, humidity, illuminance, occupancy, onOff, electricityMeter, 
  enumLookup, numeric, setupConfigureForReading
} = require('zigbee-herdsman-converters/lib/modernExtend');
const {Zcl} = require('zigbee-herdsman');


const occupancyCluster = 'msOccupancySensing';
const pirOptions = {manufacturerCode: Zcl.ManufacturerCode.TEST_VENDOR_1};  // TODO verify addr
// Time in sec for BS612
const holdTimes = [2, 5, 10, 15, 20, 30, 45, 60, 90, 120, 180, 300, 600, 900, 1800, 3600];


const pirHoldTime = enumLookup({
  name: 'pir_hold_time',
  label: 'PIR hold time',
  cluster: occupancyCluster,
  attribute: 'pirOToUDelay',
  lookup: Object.fromEntries(holdTimes.map((seconds) => [`${seconds} s`, seconds])),
  description: 'Time after the last detected motion before occupancy clears',
  entityCategory: 'config',
});


function pirSetting(args) {
  return {
    ...numeric({
      cluster: occupancyCluster,
      zigbeeCommandOptions: pirOptions,
      entityCategory: 'config',
      access: 'ALL',
      valueStep: 1,
      ...args,
    }),
    configure: [],
  };
}

// Set SENS pin voltage
const pirSensitivityID = 0xfc00;
const pirSensitivity = pirSetting({
  name: 'pir_sensitivity',
  label: 'PIR sensitivity',
  attribute: {ID: pirSensitivityID, type: Zcl.DataType.UINT8},
  description: 'Sensitivity from 0 (lowest) to 31 (highest)',
  valueMin: 0,
  valueMax: 31,
});

// Small chance that voltage on SENS pin could be in the wrong bin. Add slight offset to digipot for debugging
const pirSensitivityOffsetID = 0xfc01;
const pirSensitivityOffset = pirSetting({
  name: 'pir_sensitivity_wiper_offset',
  label: 'PIR sensitivity wiper offset',
  attribute: {ID: pirSensitivityOffsetID, type: Zcl.DataType.INT8},
  description: 'Debug offset in wiper taps. Positive values reduce sensitivity.',
  valueMin: -4,
  valueMax: 4,
});

const measurementReporting = {min: 1, max: 0, change: 0};

// Battery voltage measurement using built in electrical measurement
const batteryMeter = electricityMeter({
  cluster: 'electrical',
  electricalMeasurementType: 'dc',
  current: false,
  power: false,
  voltage: measurementReporting,
});
// Configure labels to make clear what's being reported in this cluster
const voltage = batteryMeter.exposes.find((expose) => expose.property === 'voltage');
voltage.withLabel('Battery voltage');
voltage.withHomeAssistant({...voltage.homeassistant, name: 'Battery voltage'});


// PIR LED for debugging purposes
const pirLedLabel = 'LED follows PIR';
const pirLed = onOff({
  description: 'On makes the LED follow the PIR output. Off keeps the LED off.',
  homeassistant: {name: pirLedLabel},
  powerOnBehavior: false,
});
const pirLedSwitch = pirLed.exposes.find((expose) => expose.type === 'switch');
pirLedSwitch.features.find((feature) => feature.name === 'state').withLabel(pirLedLabel);


const definition = {
  zigbeeModel: ['ESP_Stickbee_Dev'],  // TODO change back
  model: 'ESP_Stickbee_Dev',          // TODO change back
  vendor: 'Stickman Solutions LLC',
  description: 'Custom definition for ESP_Stickbee',

  // These settings define the clusters used
  extend: [
    identify(),
    temperature({reporting: measurementReporting}),
    humidity({reporting: measurementReporting}),
    illuminance({reporting: measurementReporting}),
    occupancy(),
    batteryMeter,
    pirHoldTime, pirSensitivity, pirSensitivityOffset, pirLed,
  ],

  // During pairing or reconfigure, read the sensitivity setting
  configure: setupConfigureForReading(
    occupancyCluster,
    [pirSensitivityID, pirSensitivityOffsetID],
    undefined, // Find endpoints that expose occupancy cluster
    pirOptions,
  ),
};

module.exports = definition; 
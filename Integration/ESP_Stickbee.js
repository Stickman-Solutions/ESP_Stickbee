const { identify, temperature, humidity, illuminance, occupancy, onOff, electricityMeter } = require('zigbee-herdsman-converters/lib/modernExtend');


// Battery voltage measurement using built in electrical measurement
const batteryMeter = electricityMeter({
  cluster: 'electrical',
  electricalMeasurementType: 'dc',
  current: false,
  power: false,
  voltage: {min: 1, max: 0, change: 0},
});
// Configure labels to make clear what's being reported in this cluster
const voltage = batteryMeter.exposes.find((expose) => expose.property === 'voltage');
voltage.withLabel('Battery voltage');
voltage.withHomeAssistant({...voltage.homeassistant, name: 'Battery voltage'});


const definition = {
  zigbeeModel: ['ESP_Stickbee_Dev'],  // TODO change back
  model: 'ESP_Stickbee_Dev',          // TODO change back
  vendor: 'Stickman Solutions LLC',
  description: 'Custom definition for ESP_Stickbee',

  // These settings define the clusters used
  extend: [
    identify(), temperature(), humidity(), illuminance(), occupancy(), onOff(), batteryMeter,
  ],
};

module.exports = definition; 
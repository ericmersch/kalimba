// Include I2S driver
#include <driver/i2s.h>
#include <math.h>

// Audio
// I2S Pin Definitions for ESP32-S3
#define I2S_NUM       I2S_NUM_0
#define I2S_BCK_IO    4 // bit clock
#define I2S_WS_IO     6 // Word select
#define I2S_DO_IO     5 // Data out

// Sample rate and wave parameters
const int SAMPLE_RATE = 8000; //samples per seconds
float amplitude = 2500;    // Amplitude of the sine wave
float frequency = 220; //frequency (Hz)
float phaseWave = 0;

void i2s_install() {
  // Set up I2S Processor configuration for TX only
  const i2s_config_t i2s_config = {
    .mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT,//I2S_CHANNEL_FMT_ALL_RIGHT
    .communication_format = i2s_comm_format_t(I2S_COMM_FORMAT_STAND_I2S),
    .intr_alloc_flags = 0,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false
  };

  i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL);
}

void i2s_setpin() {
  // Set I2S pin configuration for output (amp)
  const i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_BCK_IO,
    .ws_io_num = I2S_WS_IO,
    .data_out_num = I2S_DO_IO,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  i2s_set_pin(I2S_NUM, &pin_config);
}

void generateWaveOutput() {
  // Generate wave and write it to I2S buffer
    int16_t buffer[64];
    float phaseIncrement = (2.0f * PI * frequency) / SAMPLE_RATE;
    for (int l = 0; l<64;l++){//for each sample
      float value = 0;//initiate to 0
      float keyValue = sinf(phaseWave);
        // Add key to output
        value += keyValue * amplitude ;//atanf(keyValue * lfo * 2.8f) * 1.5708f * amplitude;
        phaseWave += phaseIncrement;
        if (phaseWave >= 2.0f * PI) {
            phaseWave -= 2.0f * PI;
        }
    
    buffer[l] = (int16_t)(value);
    }
  // Send the buffer to the I2S amplifier
  size_t bytesWritten;
  i2s_write(I2S_NUM, &buffer, sizeof(buffer), &bytesWritten, portMAX_DELAY);
}

void setup() {
  i2s_install();
  i2s_setpin();
}

void loop() {
  generateWaveOutput();
}

  // Include I2S driver
#include <driver/i2s.h>
#include <math.h>


/*
#include "USB.h"
#include "USBMIDI.h"
// Creates the MIDI device with specific descriptor
USBMIDI MIDI("KALIMBA");
*/

// Audio
// I2S Pin Definitions for ESP32-S3
#define I2S_NUM       I2S_NUM_0
#define I2S_BCK_IO    6 // bit clock -> (BCK)
#define I2S_WS_IO     4 // Word select -> (LCK)
#define I2S_DO_IO     5 // Data out -> (DIN)

// Sample rate and wave parameters
const int SAMPLE_RATE = 8000; //samples per seconds
float amplitude = 2500;    // Amplitude of the sine wave
float increase_rate = 0.05; //linear ramp up rate of increase
float decrease_rate = 0.9998; //exponentional ramp down factor // = exp(-1/(SAMPLE_RATE*T0))
float lfo_frequency = 1.2; //frequency of the lfo (Hz)

// Key states
#define KEY_SILENT     0 // no sound
#define KEY_PRESSED  1 // key pressed
#define KEY_RELEASED 2 // key released

// musical scales
bool program = false;//chose preset
#define KEY_TERRA     0
#define KEY_HANGDRUM  1
#define KEY_KALIMBA 2

#define WAVE_SETUP1 1
#define WAVE_SETUP2 2
#define WAVE_SETUP3 3

const int terra[]= {60,67,72,76,77,79,84,88,91}; //terra
const int hangdrum[]= {50,57,58,60,62,64,65,67,69}; //hangdrum
const int kalimba[]= {52,57,60,64,65,69,71,72,76}; // kalimba

struct TouchPad {
  const uint8_t pin;
  volatile uint8_t midiNote;
  volatile float frequency;
  const uint32_t threshold;
  volatile bool eventPending;
  volatile bool isPressed;//nécessaire?
  volatile uint8_t keyState;
  volatile float phaseWave;
  volatile float keyEnvelope;
  volatile float phaseLFO;
  volatile uint8_t scaleChoice;
  volatile uint8_t waveChoice;
};

TouchPad pads[] = {
  {1, 50,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_HANGDRUM,WAVE_SETUP1},
  {2, 57,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_HANGDRUM,WAVE_SETUP2},
  {3, 58,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_HANGDRUM,WAVE_SETUP3}, 
  {7, 60,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_KALIMBA,WAVE_SETUP1}, 
  {8, 62,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_KALIMBA,WAVE_SETUP2}, 
  {9, 64,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_KALIMBA,WAVE_SETUP3},
  {10, 65,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_TERRA,WAVE_SETUP1},
  {11, 67,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_TERRA,WAVE_SETUP2},
  {12, 69,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_TERRA,WAVE_SETUP3},
  {13, 69,100, 5000, false, false, KEY_SILENT,0,0,0,KEY_TERRA,WAVE_SETUP3}
};

const size_t NUM_PADS = sizeof(pads) / sizeof(pads[0]);

float keyFrequencies(uint8_t key){
    return 440.0f*powf(2.0f,((key-69)/12.0f));//MIDI note to frequency (Hz)
    }
/*
float goldenFrequencies(uint8_t n){
    return 100.0f*powf(1.618034f,n);//index to frequency (Hz)
    }
*/
// Single shared ISR for all pins
void ARDUINO_ISR_ATTR onTouchArgISR(void* arg) {
  TouchPad* pad = static_cast<TouchPad*>(arg);
  pad->isPressed = touchInterruptGetLastStatus(pad->pin);
  pad->eventPending = true;
}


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

void playNote(uint8_t keyIndex){

  //MIDI.noteOn(pads[keyIndex].midiNote, 64);
    if (pads[keyIndex].keyState == KEY_SILENT) {
        pads[keyIndex].keyState = 0;
    }
    pads[keyIndex].keyState = KEY_PRESSED;
}
  
  void releaseNote(uint8_t keyIndex){
  //MIDI.noteOff(pads[keyIndex].midiNote, 64);
  if (pads[keyIndex].keyState == KEY_PRESSED) {
        pads[keyIndex].keyState = KEY_RELEASED;
    }
 
  }


void generateWaveOutput() {
  // Generate wave and write it to I2S buffer
    int16_t buffer[64];
    for (int l = 0; l<64;l++){//for each sample
      float value = 0;//initiate to 0
    for (int i = 0; i < NUM_PADS; i++) {//for each note
        if (pads[i].keyState == KEY_SILENT) continue;

        // Add signal to output
        float frequency = pads[i].frequency;
        float keyValue = sinf(pads[i].phaseWave);
        float lfo = cosf(pads[i].phaseLFO);

        if (pads[i].keyState == KEY_PRESSED) {
            if (pads[i].keyEnvelope < 1) {
                pads[i].keyEnvelope += increase_rate;
                keyValue *= pads[i].keyEnvelope;
            }
            }

        // Update the amplitude if the key was released
        if (pads[i].keyState == KEY_RELEASED) {
            if (pads[i].keyEnvelope > 0.0001) {
                keyValue *= pads[i].keyEnvelope;
                pads[i].keyEnvelope *= decrease_rate;
            } else {
                pads[i].keyState = KEY_SILENT;
                pads[i].keyEnvelope = 0;
                keyValue = 0;
                pads[i].phaseLFO = 0;
            }
        }

        // Add key to output
        value += keyValue * lfo * amplitude ;//atanf(keyValue * lfo * 2.8f) * 1.5708f * amplitude;

        // Update phase

        float phaseIncrement = (2.0f * PI * frequency) / SAMPLE_RATE;
        
        pads[i].phaseWave += phaseIncrement;
        if (pads[i].phaseWave >= 2.0f * PI) {
            pads[i].phaseWave -= 2.0f * PI;
        } 

        float phaseLFOIncrement = (2.0f * PI * lfo_frequency) / SAMPLE_RATE;
        
        pads[i].phaseLFO += phaseLFOIncrement;
        if (pads[i].phaseLFO >= 2.0f * PI) {
            pads[i].phaseLFO -= 2.0f * PI;
        }
        
    }
    buffer[l] = (int16_t)(value);
    }
  // Send the buffer to the I2S amplifier
  size_t bytesWritten;
  i2s_write(I2S_NUM, &buffer, sizeof(buffer), &bytesWritten, portMAX_DELAY);
}

void setup() {
  //Serial.begin(115200);

//  MIDI.begin();
//  USB.begin();

  i2s_install();
  i2s_setpin();

  for(int i = 0;i < NUM_PADS-1;i++){
        pads[i].midiNote = hangdrum[i];
        pads[i].frequency = keyFrequencies(hangdrum[i]);
      }

  // Attach the same ISR to every pad, passing its own struct pointer
  for (size_t i = 0; i < NUM_PADS; i++) {
    touchAttachInterruptArg(pads[i].pin, onTouchArgISR, &pads[i], pads[i].threshold);
  }
}

void changeSetup(uint8_t scale_t,uint8_t wave_t){
  switch(scale_t){
   case KEY_TERRA:
      for(int i = 0;i < NUM_PADS-1;i++){
        pads[i].midiNote = terra[i];
        pads[i].frequency = keyFrequencies(terra[i]);
      }
      break;
   case KEY_KALIMBA:
      for(int i = 0;i < NUM_PADS-1;i++){
        pads[i].midiNote = kalimba[i];
        pads[i].frequency = keyFrequencies(kalimba[i]);
      }
      break;
   case KEY_HANGDRUM:
      for(int i = 0;i < NUM_PADS-1;i++){
        pads[i].midiNote = hangdrum[i];
        pads[i].frequency = keyFrequencies(hangdrum[i]);
      }
      break;
  }
   switch(wave_t){
    case WAVE_SETUP1:
      increase_rate = 0.05;
      decrease_rate = 0.9998;
      lfo_frequency = 1.2;
      break;
    case WAVE_SETUP2:
      increase_rate = 0.00005;
      decrease_rate = 0.9998;
      lfo_frequency = 1.2;
      break;
    case WAVE_SETUP3:
      increase_rate = 0.05;
      decrease_rate = 0.9998;
      lfo_frequency = 0.0;
      break;
  } 
}

void loop() {
  for (size_t i = 0; i < NUM_PADS; i++) {
    if (pads[i].eventPending) {
      // Briefly disable interrupts while reading/clearing multi-by//te flags safely
      noInterrupts();
      pads[i].eventPending = false;
      bool pressed = pads[i].isPressed;
      interrupts();
      if (pressed) {
      if(pads[i].pin == 13){
         program = true;
      }else if(program){
          changeSetup(pads[i].scaleChoice,pads[i].waveChoice);
          program = false;
        }else{
       // Serial.printf("%d (GPIO %d) -> PRESSED\n", pads[i].midiNote, pads[i].pin);
        playNote(i);
        }
      }else if(!(pads[i].pin == 13)) {
       // Serial.printf("%d (GPIO %d) -> RELEASED\n", pads[i].midiNote, pads[i].pin);
        releaseNote(i);
      }
    }
  }
  generateWaveOutput();
}

#include "USB.h"
#include "USBMIDI.h"
// Creates the MIDI device with specific descriptor
USBMIDI MIDI("ESP MIDI Device");

void setup() {
  // put your setup code here, to run once:
  MIDI.begin();
  USB.begin();
}

void loop() {
  // put your main code here, to run repeatedly:
  MIDI.noteOn(48, 64);
  delay(1000);
  MIDI.noteOff(48, 0);
  delay(1000);
}

#include <Arduino.h>
#include <iostream>
#include <SPI.h>
#include <SD.h>
#include "FS.h"

// Debug Mode
#define DEBUG true

// Button Handling
#define BUTTONS A2

const int button_resting = 1014.8;
const int button_offset = 100;

const float button_SW1 = 13.976;
const float button_SW2 = 40.5549;
const float button_SW3 = 65.8231;
const float button_SW4 = 89.7521;
const int button_offset_norm = 5;

const float button_SW5 = 341.2841;
const float button_SW6 = 451.7377;
const int button_offset_ctrl = 20;

int button_pressed = 0;
int button_pressed_last = 0;

bool checkReading(float target, int reading, int offset, int num);
int buttonHandling(int flags);

// Power Handling
bool manualWake;
const int shutdownFlag = 3000; // 3 Seconds

void shutdown(bool clean); // Clean determines if immediate or proper
void restart(bool clean); // Cleanly restart or quickly restart

// SD Card Management
#define SD_Clock = A3

int wait_time;
int time_waited;
bool standby;
bool shipping;

void parse_line(String line);
void check_settings();
void write_settings();

// Utility
const int delay_interval = 500; // Time to wait per check interval

bool held_button(float button, int offset, int num, int flag);
void debug_message();

void setup() {
  if (DEBUG) {
    Serial.begin(115200);
    while (!Serial);
  } // No serial is going to be opened if we are in release mode

  pinMode(BUTTONS, INPUT_PULLUP);

  int button_reading = analogRead(BUTTONS);
  bool pwr_button = checkReading(button_SW6, button_reading, button_offset_ctrl, 6);
  bool rst_button = checkReading(button_SW5, button_reading, button_offset_ctrl, 5);

  if (rst_button) {
    bool held = held_button(button_SW5, button_offset_ctrl, 5, 2000); // Check if button was held for more than 2 seconds (2000ms)
    if (held) {
      restart(false); // Restart immediately
    } else {
      restart(true); // Restart cleanly
    }
  } else // force pwr_button check to run ONLY if this wasnt true, in case restart fails.

  if (pwr_button) {
    bool held = held_button(button_SW6, button_offset_ctrl, 6, 3000); // Check if button was held for more than 3 seconds (3000ms)
    if (held) {
      debug_message("Shut down command recieved.");

      shutdown(true); // Cleanly shutdown, no reason to immediately shutdown here.
    } else {
      manualWake = true;
    }
  } else {
    manualWake = false;
  }

  if (manualWake) {
    // Update immediately (full refresh if no changes, so its clear to the user that it heard the input)
    debug_message("Manually woken up.");
  } else {
    // Check for wait interval to ensure its the right time to actually run
    debug_message("Automatically woken up.");
    // Check for updates, update partially if small, full refresh if big
  }
}

void debug_message() {
  if (DEBUG) {
    std::cout << '\n';
  }
}

template<typename T, typename... Args>
void debug_message(T first, Args... args) {
  std::cout << first;
  debug_message(args...);
}

bool held_button(float button, int offset, int num, int flag) {
  int heldFor = 0;

  while(button_pressed != -num) {
    delay(delay_interval);
    heldFor += delay_interval;

    checkReading(button, analogRead(BUTTONS), offset, num);
  }

  debug_message("Button #", num, " held for ", heldFor, " seconds.");

  if (heldFor > flag) {
    return true;
  } else {
    return false;
  }
}

void shutdown(bool clean) {
  if (clean) {
    // switch screen to turned off screen
  }
  // update shutdown interval to negative value (indicates shutdown while retaining wait time)
}

void restart(bool clean) {
  if (clean) {
    // switch to restart screen
  }
  esp_restart();
}

int buttonHandling(int flags) {
  int reading = analogRead(BUTTONS);

  debug_message(">button_val:", String(reading));

  checkReading(button_resting, reading, button_offset, 0);
  checkReading(button_SW1, reading, button_offset_norm, 1);
  checkReading(button_SW2, reading, button_offset_norm, 2);
  checkReading(button_SW3, reading, button_offset_norm, 3);
  checkReading(button_SW4, reading, button_offset_norm, 4);
  checkReading(button_SW5, reading, button_offset_ctrl, 5);
  checkReading(button_SW6, reading, button_offset_ctrl, 6);

  if (button_pressed_last != button_pressed) {
    if (button_pressed != 0) {
      return button_pressed;
    } else {
      return -button_pressed_last;
    }
  }
}

bool checkReading(float target, int reading, int offset, int num) {
  int range = abs(target - float(reading));
  if (range < offset) {
    button_pressed_last = button_pressed;
    button_pressed = num;
    return true;
  } else {
    return false;
  }
}

void parse_line(String line) {
  line.replace(" ", "");
  line.replace("\r", "");
  line.replace("\n", "");

  if (line.length() == 0 || line.startsWith("//")) {
    return;
  }

  int equals_index = line.indexOf('=');
  if (equals_index == -1) return;

  String key_part = line.substring(0, equals_index);
  String value_part = line.substring(equals_index + 1);

  if (key_part.endsWith("wait_time")) {
    wait_time = value_part.toInt(); // In minutes
  } else if (key_part.endsWith("time_waited")) {
    time_waited = value_part.toInt(); // Elapsed time in minutes
  } else if (key_part.endsWith("standby") || key_part.endsWith("shipping")) {
    value_part.toLowerCase();

    if (value_part == "true" || value_part == "1") {
      if (key_part.endsWith("standby")) {
        standby = true;
      } else {
        standby = false;
      }

      if (key_part.endsWith("shipping")) {
        shipping = true;
      } else {
        shipping = false;
      }
    }
  }
}
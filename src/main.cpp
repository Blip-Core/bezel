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
int buttonHandling(int flags = 0);

// Power Handling
bool manual_wake;
const int shutdown_flag = 3000; // 3 Seconds
const int restart_flag = 2000; // 2 Seconds
bool wake = false;
int timeout_delay = 10000; // 1 minute of no input to go to sleep (doesnt apply when mode is 2 [setup])
int timeout_tick;
int loop_delay = 50; // How quickly the loop() runs at

void shutdown(bool clean); // Clean determines if immediate or proper
void restart(bool clean); // Cleanly restart or quickly restart
void finish(bool clean); // Finish working and go to sleep

// SD Card Management
#define SD_CLOCK D3

int wait_time;
int time_waited;
bool standby;
bool shipping;
bool sd_init;

void parse_line(String line);
void check_settings();
void write_settings();

// Utility
const int delay_interval = 500; // Time to wait per check interval
int mode = 1; // 1: Standard, 2: Setup, 3: User (stays awake longer)

bool held_button(float button, int offset, int num, int flag);
void debug_message(String message);

void setup() {
  if (DEBUG) {
    Serial.begin(115200);
    while (!Serial);
  } // No serial is going to be opened if we are in release mode

  if (!SD.begin(SD_CLOCK)) {
    sd_init = false;
  } else {
    sd_init = true;
  }

  pinMode(BUTTONS, INPUT_PULLUP);

  check_settings(); // Get current settings
  int button_reading = analogRead(BUTTONS);
  bool pwr_button = checkReading(button_SW6, button_reading, button_offset_ctrl, 6);
  bool rst_button = checkReading(button_SW5, button_reading, button_offset_ctrl, 5);

  // reset button does nothing when in "shipping" state.
  if (rst_button || !shipping) {
    bool held = held_button(button_SW5, button_offset_ctrl, 5, restart_flag); // Check if button was held for more than 2 seconds (2000ms)
    if (held) {
      restart(false); // Restart immediately
    } else {
      restart(true); // Restart cleanly
    }
  } else // force pwr_button check to run ONLY if this wasnt true, in case restart fails.

  if (pwr_button) {
    bool held = held_button(button_SW6, button_offset_ctrl, 6, shutdown_flag); // Check if button was held for more than 3 seconds (3000ms)
    if (held) {
      if (standby) {
        debug_message("Shut down command recieved.");
        standby = false; // Update shutdown state
        write_settings(); // Update settings before shutting down
        shutdown(true); // Cleanly shutdown, no reason to immediately shutdown here.
      } else {
        debug_message("Turn on command recieved");
        standby = true;

        if (shipping) {
          // Product turned on for the first time
          shipping = false;
          wait_time = 10;
          time_waited = 0;
          mode = 2; // Change our operating mode to setup
        }

        write_settings(); // Update these new settings
        wake = true; // Use pre-existing function setup to update screen to actual content
      }
    } else {
      manual_wake = true;
    }
  } else {
    manual_wake = false;
  }

  if (manual_wake) {
    // Update immediately (full refresh if no changes, so its clear to the user that it heard the input)
    debug_message("Manually woken up.");
    wake = true;
    mode = 3;
  } else {
    // Check for wait interval to ensure its the right time to actually run
    debug_message("Automatically woken up.");
    time_waited += 10; // TPL5110 chip hardcoded to 10 minutes
    if (time_waited > wait_time) {
      time_waited = 0; // reset wait timer
      wake = true;
      mode = 1;
      if (shipping) {
        // refresh here (We waited 6 whole months for this)
        finish(true);
      }
    }
  }

  if (wake && mode == 1) {
    // Automatic wake, just update and sleep
    // Update screen

    // Go to sleep
    finish(true);
    // Code wont pass this comment normally
  }

  if (!wake) {
    finish(false); // the clean variable for finish is really for just if we need to write settings first or not
  }
}

void loop() {
  buttonHandling(); // Update button states each loop
  // Likely going to be for screen navigation, but not just regular updates

  if (wake) {
    if (mode == 2) {
      // Setup mode (user turned on tablet for first time)
    } else
    if (mode == 3) {
      // Mode 1 will never be called here anymore, as it gets caught in setup
      // Mode 3 means user has manually woke up the tablet
    }
  } else {
    // Wake has been updated to false, meaning operation has finished
    finish(true); // Save values in case they changed in the meantime
  }

  if (timeout_tick > timeout_delay) {
    // Timeout reached
    if (mode == 3) {
      // Mode 3 is normal user wake up, so we actually want to sleep now
      finish(true);
      // Delay stuff isnt changed as this is a user timeout, it would stay the same since the TPL chip would be waiting
    }
    // Tablet wont turn off in mode 2 (setup)
  }

  delay(loop_delay);
  timeout_tick += loop_delay;
}

void finish(bool clean) {
  // code to turn off here (like going to sleep)
  debug_message("Going to sleep.");

  if (clean) {
    write_settings();
  }

  // Use DELAY pin on TPL5110
}

void debug_message(String message) {
  if (DEBUG) {
    // Having the String message took way longer than I care to admit :/
    Serial.println(message);
  }
}

bool held_button(float button, int offset, int num, int flag) {
  int heldFor = 0;

  while(button_pressed != -num) {
    delay(delay_interval);
    heldFor += delay_interval;

    checkReading(button, analogRead(BUTTONS), offset, num);
    // Lets us accurately determine how long the button was actually pressed for
  }

  debug_message("Button #" + String(num) + " held for " + String(heldFor) + " seconds.");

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

  // Call finish command to actually turn off
  finish(true); // clean set to true to save settings before turning off
}

void restart(bool clean) {
  if (clean) {
    // switch to restart screen
  }
  esp_restart(); // Standard function to restart chip
}

int buttonHandling(int flags) {
  int reading = analogRead(BUTTONS);

  debug_message(">button_val:" + String(reading));

  checkReading(button_resting, reading, button_offset, 0);
  checkReading(button_SW1, reading, button_offset_norm, 1);
  checkReading(button_SW2, reading, button_offset_norm, 2);
  checkReading(button_SW3, reading, button_offset_norm, 3);
  checkReading(button_SW4, reading, button_offset_norm, 4);
  checkReading(button_SW5, reading, button_offset_ctrl, 5);
  checkReading(button_SW6, reading, button_offset_ctrl, 6);
  // Get readings from every single button one at a time

  if (button_pressed_last != button_pressed) {
    if (button_pressed != 0) {
      return button_pressed;
    } else {
      return -button_pressed_last;
      // Inverse button indicates to rest of program that it was released
    }
  }
  return button_pressed;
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

void check_settings() {
  if (!sd_init) {
    debug_message("SD Card not initialized!");
    return;
  }

  File config_file = SD.open("/settings.dat");

  if (!config_file) {
    debug_message("Failed to open settings!");
  } else {
    while (config_file.available()) {
      String line = config_file.readStringUntil('\n');
      parse_line(line);
    }
    config_file.close();

    debug_message("Updated settings!");
  }
}

void write_settings() {
  if (!sd_init) {
    debug_message("SD Card not initialized!");
    return;
  }

  File config_file = SD.open("/settings.dat", FILE_WRITE);

  if (!config_file) {
    debug_message("Failed to write settings!");
  } else {
    config_file.print("int wait_time = ");
    config_file.println(wait_time);

    config_file.print("float time_waited = ");
    config_file.println(time_waited);

    config_file.print("bool standby = ");
    config_file.println(standby ? "true" : "false");

    config_file.print("bool shipping = ");
    config_file.println(shipping ? "true" : "false");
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
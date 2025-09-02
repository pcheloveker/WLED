#include "wled.h"

// Greeting 2 Effect: Amber Fill Only
// Phase 1: Amber-заполнение (поворотники) - right to left, 2 times
static uint16_t mode_greeting2(void) {
  static uint16_t step = 0;
  static uint8_t repeat = 0;
  
  // Amber color (orange turn signal)
  uint32_t amberColor = SEGMENT.colors[1]; // Secondary color (amber)
  
  // Start from rightmost LED
  if (step == 0) {
    step = SEGLEN - 1;
  }
  
  // Set current position to amber color
  SEGMENT.setPixelColor(step, amberColor);
  step--;
  
  // Check if we've filled the entire strip
  if (step < 0) {
    repeat++;
    if (repeat < 2) {
      // Repeat amber fill - clear screen first
      SEGMENT.fadeToBlackBy(255);
      step = SEGLEN - 1;
    } else {
      // After 2 repeats, restart the effect
      repeat = 0;
      step = SEGLEN - 1;
    }
  }
  
  // Delay: 250ms / 120 LEDs ≈ 2ms, but using 20ms for visibility
  return 20;
}

static const char _data_FX_MODE_GREETING2[] PROGMEM = "Greeting 2@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Greeting2EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t greeting2EffectId = 255; // Will be set to actual ID after adding effect
  
  // Button pin configuration - using GPIO14 (D5) to avoid conflict with D3
  int buttonPin = 14; // GPIO14 (D5)
  
 public:
  void setup() override {
    // Add the Greeting 2 effect and get its actual ID
    greeting2EffectId = strip.addEffect(255, &mode_greeting2, _data_FX_MODE_GREETING2);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Greeting 2 effect ID: "));
    DEBUG_PRINTLN(greeting2EffectId);
    
    // Setup button pin
    pinMode(buttonPin, INPUT_PULLUP);
  }
  
  void loop() override {
    if (!enabled) return;
    
    // Check button state
    bool currentButtonState = !digitalRead(buttonPin); // Inverted because of pullup
    
    // Detect button press (rising edge)
    if (currentButtonState && !buttonPressed) {
      buttonPressed = true;
      lastButtonPress = millis();
      
      // Start Greeting 2 effect
      startGreeting2Effect();
    }
    
    // Detect button release (falling edge)
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      
      // Stop effect when button is released
      stopGreeting2Effect();
    }
  }
  
  void startGreeting2Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Activate Greeting 2 effect using the correct ID
    strip.getSegment(0).setMode(greeting2EffectId);
    
    effectActive = true;
    
    // Log the activation
    DEBUG_PRINTLN(F("Greeting 2 effect activated"));
  }
  
  void stopGreeting2Effect() {
    if (!effectActive) return;
    
    // Restore previous effect
    strip.getSegment(0).setMode(previousEffect);
    
    effectActive = false;
    
    // Log the deactivation
    DEBUG_PRINTLN(F("Greeting 2 effect deactivated"));
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/greeting2"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startGreeting2Effect();
      request->send(200, "application/json", "{\"status\":\"Greeting 2 effect activated\"}");
    });
    
    server.on(F("/greeting2"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopGreeting2Effect();
      request->send(200, "application/json", "{\"status\":\"Greeting 2 effect deactivated\"}");
    });
    
    server.on(F("/greeting2"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Greeting2EffectUsermod greeting2_effect;
REGISTER_USERMOD(greeting2_effect);

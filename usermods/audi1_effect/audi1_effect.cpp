#include "wled.h"

// Audi 1 Effect: Simplified Audi-style block animation
// Global flag to reset the effect state
bool resetAudi1Effect = false;

static uint16_t mode_audi1(void) {
  static uint16_t step = 0;
  static uint8_t phase = 0; // 0: moving blocks, 1: wave brightness
  static uint32_t lastStep = 0;
  static uint32_t stepDelay = 50; // Default delay
  static uint8_t lastEffectMode = 255;
  
  // Check if we need to reset the effect state
  if (resetAudi1Effect || strip.getMainSegment().mode != lastEffectMode) {
    step = 0;
    phase = 0;
    lastStep = 0;
    stepDelay = 50;
    resetAudi1Effect = false;
    lastEffectMode = strip.getMainSegment().mode;
  }
  
  const uint8_t BLOCK_SIZE = 12;
  const uint8_t NUM_BLOCKS = 8;
  
  // Color ~4000K
  uint32_t blockColor = SEGMENT.color_from_palette(0, false, true, 0);
  if (SEGMENT.palette == 0) blockColor = SEGMENT.colors[0];
  
  if (phase == 0) {
    // Moving blocks phase - simplified
    if (step < SEGLEN) {
      if (strip.now - lastStep >= stepDelay) {
        SEGMENT.fadeToBlackBy(25);
        
        // Calculate which block we're on
        uint8_t currentBlock = step / BLOCK_SIZE;
        if (currentBlock < NUM_BLOCKS) {
          // Draw the current block
          uint16_t blockStart = step;
          for (uint8_t k = 0; k < BLOCK_SIZE; k++) {
            if (blockStart + k < SEGLEN) {
              SEGMENT.setPixelColor(blockStart + k, blockColor);
            }
          }
        }
        
        step++;
        lastStep = strip.now;
        
        // Check if all blocks are placed
        if (step >= NUM_BLOCKS * BLOCK_SIZE) {
          phase = 1;
          step = SEGLEN - 1;
          stepDelay = 20;
        }
      }
    }
  } else {
    // Wave brightness phase
    if (step >= 0 && strip.now - lastStep >= stepDelay) {
      for (uint16_t j = 0; j < SEGLEN; j++) {
        if (j >= step) {
          SEGMENT.setPixelColor(j, blockColor);
        } else {
          SEGMENT.setPixelColor(j, blockColor);
          // Dim the color by reducing brightness
          uint32_t dimmedColor = SEGMENT.getPixelColor(j);
          dimmedColor = (dimmedColor >> 1) & 0x7F7F7F; // Reduce brightness by half
          SEGMENT.setPixelColor(j, dimmedColor);
        }
      }
      
      step--;
      lastStep = strip.now;
      
      if (step < 0) {
        // Effect complete, keep all LEDs at full brightness
        for (uint16_t i = 0; i < SEGLEN; i++) {
          SEGMENT.setPixelColor(i, blockColor);
        }
        return 1000; // Long delay to keep effect visible
      }
    }
  }
  
  return 10; // Delay between frames (ms)
}

static const char _data_FX_MODE_AUDI1[] PROGMEM = "Audi 1@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Audi1EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t audi1EffectId = 255; // Will be set to actual ID after adding effect
  
  // Button pin configuration
  int buttonPin = 0; // GPIO0 (D3), can be changed
  
 public:
  void setup() override {
    // Add the Audi 1 effect and get its actual ID
    audi1EffectId = strip.addEffect(255, &mode_audi1, _data_FX_MODE_AUDI1);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Audi 1 effect ID: "));
    DEBUG_PRINTLN(audi1EffectId);
    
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
      
      // Start Audi 1 effect
      startAudi1Effect();
    }
    
    // Detect button release (falling edge)
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      
      // Stop effect when button is released
      stopAudi1Effect();
    }
    
    // Check if effect mode changed (effect was restarted via app)
    static uint8_t lastKnownEffectMode = 255;
    uint8_t currentEffectMode = strip.getMainSegment().mode;
    if (currentEffectMode != lastKnownEffectMode) {
      // Effect mode changed
      if (currentEffectMode == audi1EffectId) {
        // Our effect is now active, reset the state
        resetAudi1EffectState();
      }
      lastKnownEffectMode = currentEffectMode;
    }
  }
  
  void startAudi1Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Reset the effect state before starting
    resetAudi1EffectState();
    
    // Activate Audi 1 effect using the correct ID
    strip.getSegment(0).setMode(audi1EffectId);
    
    effectActive = true;
    
    // Log the activation
    DEBUG_PRINTLN(F("Audi 1 effect activated"));
  }
  
  void stopAudi1Effect() {
    if (!effectActive) return;
    
    // Restore previous effect
    strip.getSegment(0).setMode(previousEffect);
    
    effectActive = false;
    
    // Log the deactivation
    DEBUG_PRINTLN(F("Audi 1 effect deactivated"));
  }
  
  void resetAudi1EffectState() {
    resetAudi1Effect = true;
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/audi1"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startAudi1Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 1 effect activated\"}");
    });
    
    server.on(F("/audi1"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopAudi1Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 1 effect deactivated\"}");
    });
    
    server.on(F("/audi1"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Audi1EffectUsermod audi1_effect;
REGISTER_USERMOD(audi1_effect);

#include "wled.h"

// Global flag to reset the effect state
bool resetAudi2Effect = false;

// Audi 2 Effect: Moving wave with brightening tail (opposite to RED signal)
static uint16_t mode_audi2(void) {
  static uint16_t currentPosition = 0;
  static uint32_t lastStep = 0;
  static uint8_t cycleCount = 0;
  static uint8_t lastEffectMode = 255;
  
  // Audi1 phases variables
  static uint8_t audi1Phase = 0;
  static uint8_t currentBlock = 0;
  static uint16_t step = 0;
  static uint16_t blockEnd = 0;
  static uint16_t blockStart = 0;
  static uint16_t target = 0;
  static uint32_t stepDelay = 0;
  
  // Check if we need to reset the effect state
  if (resetAudi2Effect || strip.getMainSegment().mode != lastEffectMode) {
    currentPosition = 0;
    lastStep = 0;
    cycleCount = 0;
    resetAudi2Effect = false;
    lastEffectMode = strip.getMainSegment().mode;
    
    // Reset Audi1 phase variables
    audi1Phase = 0;
    currentBlock = 0;
    step = 0;
    blockEnd = 0;
    blockStart = 0;
    target = 0;
    stepDelay = 0;
    
    // Clear all LEDs when starting/resetting the effect
    SEGMENT.fadeToBlackBy(255);
  }
  
  const uint8_t MAX_CYCLES = 2; // Effect runs only 2 times
  
  // Audi1 effect constants
  const uint8_t BLOCK_SIZE = 12;
  const uint8_t NUM_BLOCKS = SEGLEN / BLOCK_SIZE;
  const uint16_t MOVE_TOTAL_DURATION = 2000;  // 2 seconds for block movement
  const uint16_t WAVE_TOTAL_DURATION = 1000;  // 1 second for wave
  const uint8_t INITIAL_BRIGHTNESS = 120;     // 50% brightness
  
  // Always update - remove timing restriction for debugging
  // if (strip.now - lastStep >= FRAME_DELAY) {
  
  // Debug: show current state every frame
  static uint32_t lastDebugTime = 0;
  if (strip.now - lastDebugTime >= 1000) { // Print debug every second
    DEBUG_PRINT(F("State: cycleCount="));
    DEBUG_PRINT(cycleCount);
    DEBUG_PRINT(F(", MAX_CYCLES="));
    DEBUG_PRINT(MAX_CYCLES);
    DEBUG_PRINT(F(", audi1Phase="));
    DEBUG_PRINT(audi1Phase);
    DEBUG_PRINT(F(", currentPosition="));
    DEBUG_PRINTLN(currentPosition);
    lastDebugTime = strip.now;
  }
  
  // Check if we should stop the effect
  if (cycleCount >= MAX_CYCLES) {
    // Effect completed, turn off all LEDs
    SEGMENT.fadeToBlackBy(255);
    return 0;
  }
  
  // Check if we're still in Audi2 cycles or should start Audi1 phases
  if (cycleCount < MAX_CYCLES) {
    // Debug: show current state
    static uint8_t lastDebugCycle = 255;
    if (cycleCount != lastDebugCycle) {
      DEBUG_PRINT(F("Current cycle: "));
      DEBUG_PRINT(cycleCount);
      DEBUG_PRINT(F(" / "));
      DEBUG_PRINTLN(MAX_CYCLES);
      lastDebugCycle = cycleCount;
    }
    
    // Force transition to Audi1 after too many frames (safety mechanism)
    static uint32_t frameCount = 0;
    frameCount++;
    if (frameCount > 1000) { // After 1000 frames, force transition
      DEBUG_PRINTLN(F("Safety: forcing transition to Audi1 after too many frames"));
      cycleCount = MAX_CYCLES;
      frameCount = 0;
    }
    
    // Audi2 effect - moving wave with brightening tail
    
    // Create brightening effect (opposite to fadeToBlackBy)
    // This makes the tail become brighter over time
    for (uint16_t i = 0; i < SEGLEN; i++) {
      uint32_t currentColor = SEGMENT.getPixelColor(i);
      if (currentColor != 0) {
        // Increase brightness of existing pixels (opposite to fadeToBlackBy)
        uint8_t r = (currentColor >> 16) & 0xFF;
        uint8_t g = (currentColor >> 8) & 0xFF;
        uint8_t b = currentColor & 0xFF;
        
        // Brighten by reducing the "darkness"
        r = r + ((255 - r) * 40 / 255); // Brighten by 40/255
        g = g + ((255 - g) * 40 / 255);
        b = b + ((255 - b) * 40 / 255);
        
        // Ensure we don't exceed 255
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        
        uint32_t brightenedColor = (r << 16) | (g << 8) | b;
        SEGMENT.setPixelColor(i, brightenedColor);
      }
    }
    
    // Add new orange pixels at current position - light up 2 LEDs at once
    if (currentPosition < SEGLEN) {
      // Create orange color with full brightness
      uint32_t orangeColor = (0xFF << 16) | (0x80 << 8) | 0x00; // RGB(255, 128, 0)
      SEGMENT.setPixelColor(currentPosition, orangeColor);
      
      // Also light up the next LED if available
      uint16_t nextPosition = currentPosition + 1;
      if (nextPosition < SEGLEN) {
        SEGMENT.setPixelColor(nextPosition, orangeColor);
      }
    }
    
    // Move forward faster - 2 LEDs per frame
    currentPosition += 2;
    lastStep = strip.now;
    
    // Check if wave has reached the end
    if (currentPosition >= SEGLEN) {
      // Wave complete, start next cycle
      currentPosition = 0;
      cycleCount++;
      
      // Debug: print cycle completion
      DEBUG_PRINT(F("Audi2 cycle "));
      DEBUG_PRINT(cycleCount);
      DEBUG_PRINTLN(F(" completed"));
      
      // Clear all LEDs for next cycle or transition
      SEGMENT.fadeToBlackBy(255);
      
      if (cycleCount < MAX_CYCLES) {
        // Continue with next Audi2 cycle
        return 200; // 200ms delay before next cycle
      } else {
        // All Audi2 cycles completed, start Audi1 phases
        DEBUG_PRINTLN(F("All Audi2 cycles completed, starting Audi1"));
        return 100; // Short delay before starting Audi1
      }
    }
  
  } else {
    // Audi1 phases - after completing 2 Audi2 cycles
    
    // Debug: print phase transition
    static bool phaseTransitionPrinted = false;
    if (!phaseTransitionPrinted) {
      DEBUG_PRINTLN(F("Transitioning to Audi1 phases"));
      phaseTransitionPrinted = true;
    }
    
    // Color ~4000K (warm white) for Audi1
    uint32_t blockColor = SEGMENT.color_from_palette(0, false, true, 0);
    if (SEGMENT.palette == 0) {
      blockColor = (255 << 16) | (241 << 8) | 224; // RGB(255, 241, 224) ~4000K
    }
    
    if (audi1Phase == 0) {
        // Phase 0: Moving blocks from right to left
        DEBUG_PRINTLN(F("Audi1 Phase 0: Moving blocks"));
        if (currentBlock < NUM_BLOCKS) {
          if (step == 0) {
            // Initialize this block
            blockEnd = SEGLEN - (currentBlock * BLOCK_SIZE);
            blockStart = 0;
            target = blockEnd - BLOCK_SIZE;
            
            // Calculate step delay for smooth movement
            uint16_t totalSteps = target - blockStart + 1;
            stepDelay = MOVE_TOTAL_DURATION / (NUM_BLOCKS * totalSteps);
            
            // Clear all LEDs
            SEGMENT.fadeToBlackBy(255);
          }
          
          if (strip.now - lastStep >= stepDelay) {
            // Clear previous frame
            SEGMENT.fadeToBlackBy(255);
            
            // Draw fixed blocks on the right
            for (uint16_t j = blockEnd; j < SEGLEN; j++) {
              SEGMENT.setPixelColor(j, blockColor);
            }
            
            // Draw moving block
            if (step <= target - blockStart) {
              for (uint8_t k = 0; k < BLOCK_SIZE; k++) {
                uint16_t pixelIndex = blockStart + step + k;
                if (pixelIndex < SEGLEN) {
                  SEGMENT.setPixelColor(pixelIndex, blockColor);
                }
              }
            }
            
            step++;
            lastStep = strip.now;
            
            // Check if this block is complete
            if (step > target - blockStart) {
              // Move to next block
              currentBlock++;
              step = 0;
            }
          }
        } else {
          // All blocks completed, move to wave phase
          audi1Phase = 1;
          step = SEGLEN - 1;
          lastStep = strip.now;
          stepDelay = WAVE_TOTAL_DURATION / SEGLEN;
        }
        
      } else if (audi1Phase == 1) {
        // Phase 1: Wave brightness from end to start
        if (step >= 0 && strip.now - lastStep >= stepDelay) {
          // Update all LEDs
          for (uint16_t j = 0; j < SEGLEN; j++) {
            if (j >= step) {
              // Full brightness for LEDs >= current step
              SEGMENT.setPixelColor(j, blockColor);
            } else {
              // Dimmed brightness for LEDs < current step
              uint32_t dimmedColor = blockColor;
              // Reduce brightness to INITIAL_BRIGHTNESS level
              uint8_t r = ((dimmedColor >> 16) & 0xFF) * INITIAL_BRIGHTNESS / 255;
              uint8_t g = ((dimmedColor >> 8) & 0xFF) * INITIAL_BRIGHTNESS / 255;
              uint8_t b = (dimmedColor & 0xFF) * INITIAL_BRIGHTNESS / 255;
              dimmedColor = (r << 16) | (g << 8) | b;
              SEGMENT.setPixelColor(j, dimmedColor);
            }
          }
          
          step--;
          lastStep = strip.now;
          
          if (step < 0) {
            // Wave complete, move to final state
            audi1Phase = 2;
            step = 0;
          }
        }
        
      } else if (audi1Phase == 2) {
        // Phase 2: Final state - all LEDs at full brightness
        if (step == 0) {
          // Set all LEDs to full brightness
          for (uint16_t i = 0; i < SEGLEN; i++) {
            SEGMENT.setPixelColor(i, blockColor);
          }
          step = 1;
        }
        
        // Keep effect visible for a long time
        return 1000; // 1 second delay
      }
    }
    // Default return for smooth animation
    return 10; // Small delay between frames
  }
  
  

static const char _data_FX_MODE_AUDI2[] PROGMEM = "Audi 2@!;Speed;Intensity;Custom1;Custom2;";

/////////////////////
//  UserMod Class  //
/////////////////////

class Audi2EffectUsermod : public Usermod {
 private:
  bool enabled = true;
  bool buttonPressed = false;
  uint32_t lastButtonPress = 0;
  uint8_t previousEffect = 0;
  bool effectActive = false;
  uint8_t audi2EffectId = 255; // Will be set to actual ID after adding effect
  
  // Button pin configuration - using GPIO14 (D5) to avoid conflict with D3
  int buttonPin = 14; // GPIO14 (D5)
  
 public:
  void setup() override {
    // Add the Audi 2 effect and get its actual ID
    audi2EffectId = strip.addEffect(255, &mode_audi2, _data_FX_MODE_AUDI2);
    
    // Debug: print the actual effect ID
    DEBUG_PRINT(F("Audi 2 effect ID: "));
    DEBUG_PRINTLN(audi2EffectId);
    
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
      
      // Start Audi 2 effect
      startAudi2Effect();
    }
    
    // Detect button release (falling edge)
    if (!currentButtonState && buttonPressed) {
      buttonPressed = false;
      
      // Stop effect when button is released
      stopAudi2Effect();
    }
    
    // Check if effect mode changed (effect was restarted via app)
    static uint8_t lastKnownEffectMode = 255;
    uint8_t currentEffectMode = strip.getMainSegment().mode;
    if (currentEffectMode != lastKnownEffectMode) {
      // Effect mode changed
      if (currentEffectMode == audi2EffectId) {
        // Our effect is now active, reset the state
        resetAudi2EffectState();
      }
      lastKnownEffectMode = currentEffectMode;
    }
  }
  
  void startAudi2Effect() {
    if (effectActive) return; // Already active
    
    // Store current effect
    previousEffect = strip.getSegment(0).mode;
    
    // Reset the effect state before starting
    resetAudi2EffectState();
    
    // Activate Audi 2 effect using the correct ID
    strip.getSegment(0).setMode(audi2EffectId);
    
    effectActive = true;
    
    // Log the activation
    DEBUG_PRINTLN(F("Audi 2 effect activated"));
  }
  
  void stopAudi2Effect() {
    if (!effectActive) return;
    
    // Restore previous effect
    strip.getSegment(0).setMode(previousEffect);
    
    effectActive = false;
    
    // Log the deactivation
    DEBUG_PRINTLN(F("Audi 2 effect deactivated"));
  }
  
  // Reset the effect's static variables
  void resetAudi2EffectState() {
    // We need to reset the static variables in mode_audi2
    // Since we can't directly access them, we'll use a global flag
    extern bool resetAudi2Effect;
    resetAudi2Effect = true;
  }
  
  // Handle API requests
  void connected() override {
    // Add API endpoints when WiFi is connected
    server.on(F("/audi2"), HTTP_POST, [this](AsyncWebServerRequest *request) {
      startAudi2Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 2 effect activated\"}");
    });
    
    server.on(F("/audi2"), HTTP_DELETE, [this](AsyncWebServerRequest *request) {
      stopAudi2Effect();
      request->send(200, "application/json", "{\"status\":\"Audi 2 effect deactivated\"}");
    });
    
    server.on(F("/audi2"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[200];
      snprintf(response, sizeof(response), 
              "{\"active\":%s}",
              effectActive ? "true" : "false");
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { return USERMOD_ID_UNSPECIFIED; }
};

static Audi2EffectUsermod audi2_effect;
REGISTER_USERMOD(audi2_effect);

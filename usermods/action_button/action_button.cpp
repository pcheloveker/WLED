#include "wled.h"

// Система событий для кнопки
enum class ActionButtonEvent {
  NONE,
  BUTTON_PRESSED,
  BUTTON_RELEASED
};

// Глобальные переменные для событий
static ActionButtonEvent lastButtonEvent = ActionButtonEvent::NONE;
static uint32_t lastEventTime = 0;

// Функции для работы с событиями
void emitButtonEvent(ActionButtonEvent event) {
  lastButtonEvent = event;
  lastEventTime = millis();
}

ActionButtonEvent getLastButtonEvent() {
  return lastButtonEvent;
}

void clearButtonEvent() {
  lastButtonEvent = ActionButtonEvent::NONE;
}

class ActionButtonUsermod : public Usermod {
private:
  bool enabled = true;
  bool lastButtonState = false;
  uint32_t lastButtonPress = 0;
  uint32_t debounceDelay = 50;
  bool actionPresetActive = false;
  bool presetsValid = false;
  uint32_t startupDelay = 0;
  const uint32_t startupDelayMs = 10000; // 10 секунд задержки после загрузки
  
  int buttonPin = 5;
  const char* actionPresetLabel = "go";
  
  // Отслеживание последнего активного эффекта
  uint8_t lastActiveEffect = 0;
  uint8_t lastActiveSpeed = 128;
  uint8_t lastActiveIntensity = 128;
  uint8_t lastActivePalette = 0;
  uint32_t lastActiveColor = 0xFFFFFF;
  bool lastActiveStateOn = false;
  uint8_t lastActiveBri = 0;
  
  // Состояние кнопки
  bool buttonPressed = false;
  uint32_t buttonPressTime = 0;
  
  String getCurrentDateTime() {
    time_t now = time(nullptr);
    struct tm* timeinfo = localtime(&now);
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d.%03lu",
             timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday,
             timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec, millis() % 1000);
    return String(buffer);
  }
  
  // Отслеживание изменений состояния WLED
  void trackStateChange() {
    // Получаем текущий эффект из первого активного сегмента
    for (size_t s = 0; s < strip.getSegmentsNum(); s++) {
      const Segment& seg = strip.getSegment(s);
      if (seg.isActive()) {
        // Проверяем, что это не наш пресет "a"
        if (!isActionPresetActive()) {
          lastActiveEffect = seg.mode;
          lastActiveSpeed = seg.speed;
          lastActiveIntensity = seg.intensity;
          lastActivePalette = seg.palette;
          lastActiveColor = seg.colors[0];
          lastActiveStateOn = bri > 0;
          lastActiveBri = bri;
          
          Serial.printf("[%s] Tracked state: on=%s, bri=%d, effect=%d, speed=%d, intensity=%d, palette=%d, color=0x%06X\n",
                        getCurrentDateTime().c_str(), lastActiveStateOn ? "true" : "false",
                        lastActiveBri, lastActiveEffect, lastActiveSpeed, lastActiveIntensity, lastActivePalette, lastActiveColor);
        }
        break;
      }
    }
  }
  
  // Проверяем, активен ли пресет "a"
  bool isActionPresetActive() {
    if (!actionPresetActive) return false;
    
    // Проверяем, что текущий пресет - это наш пресет "a"
    for (uint8_t i = 1; i <= 250; i++) {
      if (!requestJSONBufferLock(19)) continue;
      
      DynamicJsonDocument localDoc(1024);
      bool presetExists = readObjectFromFileUsingId("/presets.json", i, &localDoc);
      if (presetExists) {
        JsonObject f = localDoc.as<JsonObject>();
        if (f["ql"] && strcmp(f["ql"], actionPresetLabel) == 0) {
          releaseJSONBufferLock();
          return true;
        }
      }
      releaseJSONBufferLock();
    }
    return false;
  }
  
  // Проверяем, должно ли лента быть включена по расписанию
  bool shouldBeOnBySchedule() {
    if (!ntpConnected || (sunrise == 0 && sunset == 0)) {
      return true; // Если нет расписания, считаем что должно быть включено
    }
    
    time_t now = time(nullptr);
    struct tm* timeinfo = localtime(&now);
    uint32_t currentTime = timeinfo->tm_hour * 60 + timeinfo->tm_min;
    
    if (sunrise != 0 && sunset != 0) {
      if (sunrise < sunset) {
        return (currentTime >= sunrise && currentTime < sunset);
      } else {
        return (currentTime >= sunrise || currentTime < sunset);
      }
    } else if (sunrise != 0) {
      return (currentTime >= sunrise);
    } else if (sunset != 0) {
      return (currentTime < sunset);
    }
    
    return true;
  }
  
  // Восстановление состояния с учетом расписания
  void restoreStateWithSchedule() {
    bool shouldBeOn = shouldBeOnBySchedule();
    
    Serial.printf("[%s] Restoring state: shouldBeOn=%s, lastActiveStateOn=%s, sunrise=%lld, sunset=%lld\n",
                  getCurrentDateTime().c_str(), shouldBeOn ? "true" : "false", 
                  lastActiveStateOn ? "true" : "false", (long long)sunrise, (long long)sunset);
    
    if (shouldBeOn && lastActiveStateOn) {
      // Восстанавливаем предыдущее состояние
      bri = lastActiveBri;
      
      // Восстанавливаем параметры эффекта для всех сегментов
      for (size_t s = 0; s < strip.getSegmentsNum(); s++) {
        Segment& seg = strip.getSegment(s);
        if (seg.isActive()) {
          seg.setMode(lastActiveEffect);
          seg.speed = lastActiveSpeed;
          seg.intensity = lastActiveIntensity;
          seg.setPalette(lastActivePalette);
          seg.setColor(0, lastActiveColor);
        }
      }
      
      stateChanged = true;
      
      Serial.printf("[%s] Restored: bri=%d, effect=%d, speed=%d, intensity=%d, palette=%d, color=0x%06X\n",
                    getCurrentDateTime().c_str(), lastActiveBri, lastActiveEffect, lastActiveSpeed, 
                    lastActiveIntensity, lastActivePalette, lastActiveColor);
    } else {
      // Выключаем свет
      bri = 0;
      
      // Принудительно очищаем все пиксели
      strip.fill(BLACK);
      strip.show();
      
      stateChanged = true;
      
      Serial.printf("[%s] Turned off light (schedule or was off before)\n", getCurrentDateTime().c_str());
    }
  }
  
  // Обработка событий кнопки
  void handleButtonEvents() {
    ActionButtonEvent event = getLastButtonEvent();
    
    switch (event) {
      case ActionButtonEvent::BUTTON_PRESSED:
        Serial.printf("[%s] EVENT: Button pressed\n", getCurrentDateTime().c_str());
        
        // Ищем и активируем пресет
        if (presetsValid) {
          Serial.printf("[%s] Presets are valid, activating preset\n", getCurrentDateTime().c_str());
          activateActionPreset();
        } else {
          Serial.printf("[%s] Presets are NOT valid, cannot activate preset\n", getCurrentDateTime().c_str());
          // Попробуем активировать пресет в любом случае для отладки
          Serial.printf("[%s] Attempting to activate preset anyway for debugging\n", getCurrentDateTime().c_str());
          activateActionPreset();
        }
        
        clearButtonEvent();
        break;
        
      case ActionButtonEvent::BUTTON_RELEASED:
        Serial.printf("[%s] EVENT: Button released\n", getCurrentDateTime().c_str());
        
        // Восстанавливаем состояние
        if (presetsValid) {
          Serial.printf("[%s] Presets are valid, restoring state\n", getCurrentDateTime().c_str());
          restoreStateWithSchedule();
          actionPresetActive = false;
        } else {
          Serial.printf("[%s] Presets are NOT valid, cannot restore state\n", getCurrentDateTime().c_str());
        }
        
        clearButtonEvent();
        break;
        
      case ActionButtonEvent::NONE:
        // Нет событий для обработки
        break;
    }
  }
  
  
  // Переопределяем onStateChange для отслеживания изменений
  void onStateChange(uint8_t mode) override {
    if (!enabled || !presetsValid) return;
    
    // Отслеживаем изменения состояния только если кнопка не нажата
    if (!buttonPressed) {
      trackStateChange();
    }
  }
  
  bool validatePresets() {
    Serial.printf("[%s] Validating presets, looking for label '%s'\n", getCurrentDateTime().c_str(), actionPresetLabel);
    
    int foundPresets = 0;
    int totalPresets = 0;
    
    for (uint8_t i = 1; i <= 250; i++) {
      if (!requestJSONBufferLock(19)) {
        Serial.printf("[%s] Failed to get JSON buffer lock for preset %d\n", getCurrentDateTime().c_str(), i);
        continue;
      }
      
      DynamicJsonDocument localDoc(1024);
      if (readObjectFromFileUsingId("/presets.json", i, &localDoc)) {
        totalPresets++;
        JsonObject preset = localDoc.as<JsonObject>();
        
        // Логируем все поля пресета для отладки
        Serial.printf("[%s] Preset %d: ", getCurrentDateTime().c_str(), i);
        for (JsonPair kv : preset) {
          if (kv.value().is<const char*>()) {
            Serial.printf("%s='%s' ", kv.key().c_str(), kv.value().as<const char*>());
          } else if (kv.value().is<int>()) {
            Serial.printf("%s=%d ", kv.key().c_str(), kv.value().as<int>());
          }
        }
        Serial.println();
        
        // Показываем все найденные пресеты с метками
        // Проверяем разные возможные поля для Quick Load Label
        const char* ql = nullptr;
        if (preset["ql"].is<const char*>()) {
          ql = preset["ql"];
        } else if (preset["quickload"].is<const char*>()) {
          ql = preset["quickload"];
        } else if (preset["label"].is<const char*>()) {
          ql = preset["label"];
        }
        
        if (ql && strlen(ql) > 0) {
          foundPresets++;
          Serial.printf("[%s] Found preset %d with label '%s'\n", getCurrentDateTime().c_str(), i, ql);
          
          if (strcmp(ql, actionPresetLabel) == 0) {
            Serial.printf("[%s] MATCH! Found target preset %d with label '%s'\n", getCurrentDateTime().c_str(), i, actionPresetLabel);
            releaseJSONBufferLock();
            return true;
          }
        } else {
          Serial.printf("[%s] Preset %d has no Quick Load Label field\n", getCurrentDateTime().c_str(), i);
        }
      } else {
        // Пресет не найден - это нормально для больших номеров
        if (i <= 10) {
          Serial.printf("[%s] Preset %d not found in file\n", getCurrentDateTime().c_str(), i);
        }
      }
      releaseJSONBufferLock();
    }
    
    Serial.printf("[%s] Validation complete: %d total presets, %d with labels, target '%s' NOT FOUND\n", 
                  getCurrentDateTime().c_str(), totalPresets, foundPresets, actionPresetLabel);
    return false;
  }
  
  uint8_t findPresetByLabel(const char* label) {
    if (!label || strlen(label) == 0) return 0;
    
    for (uint8_t i = 1; i <= 250; i++) {
      if (!requestJSONBufferLock(19)) continue;
      
      DynamicJsonDocument localDoc(1024);
      if (readObjectFromFileUsingId("/presets.json", i, &localDoc)) {
        JsonObject preset = localDoc.as<JsonObject>();
        // Проверяем разные возможные поля для Quick Load Label
        const char* ql = nullptr;
        if (preset["ql"].is<const char*>()) {
          ql = preset["ql"];
        } else if (preset["quickload"].is<const char*>()) {
          ql = preset["quickload"];
        } else if (preset["label"].is<const char*>()) {
          ql = preset["label"];
        }
        
        if (ql && strcmp(ql, label) == 0) {
          releaseJSONBufferLock();
          return i;
        }
      }
      releaseJSONBufferLock();
    }
    return 0;
  }
  
  void applyPresetByLabel(const char* label) {
    uint8_t presetId = findPresetByLabel(label);
    if (presetId > 0) {
      Serial.printf("[%s] Applying preset %d (label: %s)\n", getCurrentDateTime().c_str(), presetId, label);
      ::applyPreset(presetId, CALL_MODE_BUTTON);
    } else {
      Serial.printf("[%s] ERROR: Preset '%s' not found! Cannot apply preset.\n", getCurrentDateTime().c_str(), label);
      // Не применяем пресет, если он не найден
    }
  }
  
  void activateActionPreset() {
    if (actionPresetActive) return;
    
    Serial.printf("[%s] Activating preset '%s'\n", getCurrentDateTime().c_str(), actionPresetLabel);
    
    // Проверяем, существует ли пресет перед попыткой его применить
    uint8_t presetId = findPresetByLabel(actionPresetLabel);
    if (presetId > 0) {
      applyPresetByLabel(actionPresetLabel);
      
      // Даем время пресету активироваться
      delay(100);
      
      actionPresetActive = true;
      
      // Проверяем состояние ПОСЛЕ активации пресета
      Serial.printf("[%s] DEBUG: After preset - bri=%d, on=%s\n", 
                    getCurrentDateTime().c_str(), bri, (bri > 0) ? "true" : "false");
    } else {
      Serial.printf("[%s] ERROR: Cannot activate preset '%s' - not found!\n", getCurrentDateTime().c_str(), actionPresetLabel);
      // Не устанавливаем actionPresetActive = true, если пресет не найден
    }
  }
  
public:
  void setup() override {
    pinMode(buttonPin, INPUT_PULLUP);
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH);
    
    // Инициализируем задержку запуска
    startupDelay = millis();
    
    // Инициализируем состояние кнопки при загрузке
    lastButtonState = digitalRead(buttonPin) == LOW;
    
    Serial.printf("[%s] Starting preset validation...\n", getCurrentDateTime().c_str());
    presetsValid = validatePresets();
    if (!presetsValid) {
      Serial.printf("[%s] WARNING: Preset '%s' not found, but keeping module enabled for debugging\n", 
                    getCurrentDateTime().c_str(), actionPresetLabel);
      // enabled = false; // Временно отключаем отключение модуля
    }
    
    Serial.printf("[%s] Action Button initialized - GPIO%d, enabled: %s, presetsValid: %s, startup delay: %u ms\n", 
                  getCurrentDateTime().c_str(), buttonPin, enabled ? "true" : "false", 
                  presetsValid ? "true" : "false", startupDelayMs);
  }
  
  void loop() override {
    if (!enabled) {
      Serial.printf("[%s] Action Button is DISABLED\n", getCurrentDateTime().c_str());
      return;
    }
    
    // Проверяем задержку запуска
    if (millis() - startupDelay < startupDelayMs) {
      // Показываем оставшееся время каждые 2 секунды
      static uint32_t lastDebugTime = 0;
      if (millis() - lastDebugTime > 2000) {
        uint32_t remaining = startupDelayMs - (millis() - startupDelay);
        Serial.printf("[%s] Action Button startup delay: %u ms remaining\n", getCurrentDateTime().c_str(), remaining);
        lastDebugTime = millis();
      }
      return; // Не обрабатываем кнопку в течение первых 10 секунд
    }
    
    // Обрабатываем события кнопки
    handleButtonEvents();
    
    bool currentButtonState = digitalRead(buttonPin) == LOW;
    uint32_t currentTime = millis();
    
    // Отладочная информация о состоянии кнопки каждые 5 секунд
    static uint32_t lastButtonDebug = 0;
    if (currentTime - lastButtonDebug > 5000) {
      Serial.printf("[%s] Button state: pin=%d, state=%s, enabled=%s, presetsValid=%s\n", 
                    getCurrentDateTime().c_str(), buttonPin, currentButtonState ? "PRESSED" : "RELEASED",
                    enabled ? "true" : "false", presetsValid ? "true" : "false");
      lastButtonDebug = currentTime;
    }
    
    if (currentTime - lastButtonPress < debounceDelay) {
      return;
    }
    
    
    // Испускаем события при изменении состояния кнопки
    if (currentButtonState && !lastButtonState) {
      lastButtonPress = currentTime;
      buttonPressed = true;
      buttonPressTime = currentTime;
      digitalWrite(LED_BUILTIN, LOW);
      
      // Испускаем событие нажатия
      emitButtonEvent(ActionButtonEvent::BUTTON_PRESSED);
    }
    
    if (!currentButtonState && lastButtonState) {
      lastButtonPress = currentTime;
      buttonPressed = false;
      digitalWrite(LED_BUILTIN, HIGH);
      
      // Испускаем событие отпускания
      emitButtonEvent(ActionButtonEvent::BUTTON_RELEASED);
    }
    
    lastButtonState = currentButtonState;
  }
  
  void connected() override {
    server.on(F("/action_button_status"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[300];
      bool currentButtonState = digitalRead(buttonPin) == LOW;
      snprintf(response, sizeof(response), 
              "{\"enabled\":%s,\"presets_valid\":%s,\"button_pressed\":%s,\"action_preset_active\":%s,\"action_preset_label\":\"%s\"}",
              enabled ? "true" : "false",
              presetsValid ? "true" : "false",
              currentButtonState ? "true" : "false",
              actionPresetActive ? "true" : "false",
              actionPresetLabel);
      request->send(200, "application/json", response);
    });
    
    server.on(F("/action_button_presets"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      String response = "{\"presets\":[";
      bool first = true;
      
      for (uint8_t i = 1; i <= 250; i++) {
        if (!requestJSONBufferLock(19)) break;
        
        DynamicJsonDocument localDoc(1024);
        if (readObjectFromFileUsingId("/presets.json", i, &localDoc)) {
          JsonObject preset = localDoc.as<JsonObject>();
          if (preset["ql"].is<const char*>()) {
            const char* ql = preset["ql"];
            if (ql && strlen(ql) > 0) {
              if (!first) response += ",";
              response += "{\"id\":";
              response += i;
              response += ",\"label\":\"";
              response += ql;
              response += "\"}";
              first = false;
            }
          }
        }
        releaseJSONBufferLock();
      }
      
      response += "]}";
      request->send(200, "application/json", response);
    });
  }
  
  uint16_t getId() override { 
    return USERMOD_ID_UNSPECIFIED; 
  }
};

static ActionButtonUsermod action_button;
REGISTER_USERMOD(action_button);
#include "wled.h"

class ActionButtonUsermod : public Usermod {
 private:
  bool enabled = true;
  bool lastButtonState = false;
  uint32_t lastButtonPress = 0;
  uint32_t debounceDelay = 50;  // Задержка для защиты от дребезга (мс)
  bool presetActive = false;
  bool presetsValid = false;  // Флаг валидности пресетов
  
  // GPIO5 (D1) на D1 MINI PRO - безопасный пин для кнопок с внутренним подтягивающим резистором
  int buttonPin = 5;
  
  // Quick Load Labels пресетов
  const char* defaultPresetLabel = "d";  // Пресет по умолчанию
  const char* actionPresetLabel = "a";   // Пресет при нажатии кнопки
  
  // Функция для получения текущей даты и времени
  String getCurrentDateTime() {
    time_t now = time(nullptr);
    struct tm* timeinfo = localtime(&now);
    
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d.%03lu",
             timeinfo->tm_year + 1900,
             timeinfo->tm_mon + 1,
             timeinfo->tm_mday,
             timeinfo->tm_hour,
             timeinfo->tm_min,
             timeinfo->tm_sec,
             millis() % 1000);
    
    return String(buffer);
  }
  
  // Функция для простого логирования
  void logMessage(const char* message) {
    Serial.printf("[%s] %s\n", getCurrentDateTime().c_str(), message);
  }
  
  // Функция для проверки наличия необходимых пресетов
  bool validatePresets() {
    bool hasDefault = false;
    bool hasAction = false;
    
    for (uint8_t i = 1; i <= 250; i++) {
      if (!requestJSONBufferLock(19)) continue;
      
      if (readObjectFromFileUsingId(getPresetsFileName(), i, pDoc)) {
        JsonObject preset = pDoc->as<JsonObject>();
        if (preset["ql"].is<const char*>()) {
          const char* ql = preset["ql"];
          if (ql && strlen(ql) > 0) {
            if (strcmp(ql, defaultPresetLabel) == 0) {
              hasDefault = true;
            }
            if (strcmp(ql, actionPresetLabel) == 0) {
              hasAction = true;
            }
          }
        }
      }
      releaseJSONBufferLock();
    }
    
    return hasDefault && hasAction;
  }
  
 public:
  void setup() override {
    pinMode(buttonPin, INPUT_PULLUP);
    
    // Инициализируем LED_BUILTIN для визуальной диагностики
    pinMode(LED_BUILTIN, OUTPUT);
    digitalWrite(LED_BUILTIN, HIGH); // Выключаем LED (на D1 MINI LED активен при LOW)
    
    // Проверяем наличие необходимых пресетов
    presetsValid = validatePresets();
    
    if (presetsValid) {
      Serial.printf("[%s] Action Button usermod initialized - Button: GPIO%d (D1), Default: '%s', Action: '%s'\n", 
                    getCurrentDateTime().c_str(), buttonPin, defaultPresetLabel, actionPresetLabel);
    } else {
      Serial.printf("[%s] Action Button usermod DISABLED - Missing required presets with labels '%s' or '%s'\n", 
                    getCurrentDateTime().c_str(), defaultPresetLabel, actionPresetLabel);
      enabled = false;
    }
  }
  
  void loop() override {
    if (!enabled || !presetsValid) return;
    
    bool currentButtonState = digitalRead(buttonPin) == LOW; // Кнопка нажата когда пин LOW (замкнут на GND)
    uint32_t currentTime = millis();
    
    // Защита от дребезга - проверяем, прошло ли достаточно времени
    if (currentTime - lastButtonPress < debounceDelay) {
      return;
    }
    
    // Обработка нажатия кнопки (держим - активируем preset 'a')
    if (currentButtonState && !lastButtonState) {
      lastButtonPress = currentTime;
      digitalWrite(LED_BUILTIN, LOW); // Включаем LED (мигание)
      Serial.printf("[%s] Button pressed - activating preset with label '%s'\n", getCurrentDateTime().c_str(), actionPresetLabel);
      activateActionPreset();
    }
    
    // Обработка отжатия кнопки (отпустили - переключаемся на preset 'd')
    if (!currentButtonState && lastButtonState) {
      lastButtonPress = currentTime;
      digitalWrite(LED_BUILTIN, HIGH); // Выключаем LED
      Serial.printf("[%s] Button released - activating preset with label '%s'\n", getCurrentDateTime().c_str(), defaultPresetLabel);
      activateDefaultPreset();
    }
    
    // Сохраняем текущее состояние для следующей итерации
    lastButtonState = currentButtonState;
  }
  
  void activateActionPreset() {
    if (presetActive) {
      logMessage("Action preset already active, skipping");
      return;
    }
    
    applyPresetByLabel(actionPresetLabel);
    presetActive = true;
    
    Serial.printf("[%s] Action preset '%s' activated\n", getCurrentDateTime().c_str(), actionPresetLabel);
  }
  
  void activateDefaultPreset() {
    if (!presetActive) {
      logMessage("Default preset already active, skipping");
      return;
    }
    
    applyPresetByLabel(defaultPresetLabel);
    presetActive = false;
    
    Serial.printf("[%s] Default preset '%s' activated\n", getCurrentDateTime().c_str(), defaultPresetLabel);
  }
  
  // Функция для поиска пресета по Quick Load Label
  uint8_t findPresetByLabel(const char* label) {
    if (!label || strlen(label) == 0) return 0;
    
    Serial.printf("[%s] Searching for preset with label: '%s'\n", getCurrentDateTime().c_str(), label);
    
    // Поиск пресета по Quick Load Label
    for (uint8_t i = 1; i <= 250; i++) {
      if (!requestJSONBufferLock(19)) {
        logMessage("Failed to get JSON buffer lock");
        return 0;
      }
      
      if (readObjectFromFileUsingId(getPresetsFileName(), i, pDoc)) {
        JsonObject preset = pDoc->as<JsonObject>();
        if (preset["ql"].is<const char*>()) {
          const char* ql = preset["ql"];
          // Отладочная информация о найденных пресетах (можно отключить для уменьшения логов)
          // Serial.print("[");
          // Serial.print(getCurrentDateTime());
          // Serial.print("] Preset ");
          // Serial.print(i);
          // Serial.print(" has label: '");
          // Serial.print(ql);
          // Serial.println("'");
          
          if (ql && strcmp(ql, label) == 0) {
            releaseJSONBufferLock();
            Serial.printf("[%s] Found preset %d with label: %s\n", getCurrentDateTime().c_str(), i, label);
            return i;
          }
        }
      }
      releaseJSONBufferLock();
    }
    
    Serial.printf("[%s] Preset with label '%s' not found\n", getCurrentDateTime().c_str(), label);
    return 0;
  }
  
  void applyPresetByLabel(const char* label) {
    uint8_t presetId = findPresetByLabel(label);
    if (presetId > 0) {
      ::applyPreset(presetId, CALL_MODE_BUTTON);
      Serial.printf("[%s] Applied preset %d (label: '%s')\n", getCurrentDateTime().c_str(), presetId, label);
    } else {
      Serial.printf("[%s] Failed to apply preset with label: '%s'\n", getCurrentDateTime().c_str(), label);
    }
  }
  
  void connected() override {
    // Добавляем простой API эндпоинт для диагностики
    server.on(F("/action_button_status"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      char response[300];
      bool currentButtonState = digitalRead(buttonPin) == LOW;
      snprintf(response, sizeof(response), 
              "{\"enabled\":%s,\"presets_valid\":%s,\"button_pressed\":%s,\"preset_active\":%s,\"current_preset_label\":\"%s\"}",
              enabled ? "true" : "false",
              presetsValid ? "true" : "false",
              currentButtonState ? "true" : "false",
              presetActive ? "true" : "false",
              presetActive ? actionPresetLabel : defaultPresetLabel);
      request->send(200, "application/json", response);
    });
    
    // Добавляем эндпоинт для отображения всех пресетов с метками
    server.on(F("/action_button_presets"), HTTP_GET, [this](AsyncWebServerRequest *request) {
      String response = "{\"presets\":[";
      bool first = true;
      
      for (uint8_t i = 1; i <= 250; i++) {
        if (!requestJSONBufferLock(19)) break;
        
        if (readObjectFromFileUsingId(getPresetsFileName(), i, pDoc)) {
          JsonObject preset = pDoc->as<JsonObject>();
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

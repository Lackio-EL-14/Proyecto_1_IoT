#include <ESP32Servo.h>

class Led {
private:
  int inputPin;
public:
  Led() {}
  ~Led() {}
  void setPin(int pin) {
    inputPin = pin;
    pinMode(inputPin, OUTPUT);
  }
  int getPin() {
    return inputPin;
  }
  void turnOn() {
    digitalWrite(inputPin, HIGH);
  }
  void turnOff() {
    digitalWrite(inputPin, LOW);
  }
};

class UltrasonicSensor {
private:
  int echoPin;
  int triggerPin;
public:
  UltrasonicSensor() {}
  ~UltrasonicSensor() {}
  int getEchoPin() {
    return echoPin;
  }
  int getTriggerPin() {
    return triggerPin;
  }
  void setEchoPin(int echoPin) {
    this->echoPin = echoPin;
  }
  void setTriggerPin(int triggerPin) {
    this->triggerPin = triggerPin;
  }

  void begin() {
    pinMode(triggerPin, OUTPUT);
    pinMode(echoPin, INPUT);
  }

  float getDistanceCm() {
    digitalWrite(triggerPin, LOW);
    delayMicroseconds(2);
    digitalWrite(triggerPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(triggerPin, LOW);

    long duration = pulseIn(echoPin, HIGH, 30000);

    if (duration == 0) {
      Serial.println("Error: Sensor did not respond");
      return -1;
    }

    int distance = duration * 0.034 / 2;

    if (distance < 2 || distance > 300) {
      Serial.println("Reading out of range");
      return -1;
    }
    return distance;
  }
};

class DoorSystem {
private:
  Led& redLed;
  Led& yellowLed;
  Led& greenLed;
  Led& blueLed;
  UltrasonicSensor& sensor;
  Servo& servo;
  int distance;
  int actualAngle;
  bool activeAlarm;
  unsigned long lastBlink;
  bool ledStatus;
  int blinkingPin;
  int maxPhase = 0;  
public:
  DoorSystem(Led& redLed, Led& yellowLed, Led& greenLed, Led& blueLed, UltrasonicSensor& sensor, Servo& servo)
    : redLed(redLed), yellowLed(yellowLed), greenLed(greenLed), blueLed(blueLed),
      sensor(sensor), servo(servo) {
    this->distance = 100;
    this->actualAngle = 0;
    this->activeAlarm = false;
    this->lastBlink = 0;
    this->ledStatus = false;
    this->blinkingPin = -1;
  }
  ~DoorSystem() {}

  void turnOffLeds() {
    redLed.turnOff();
    yellowLed.turnOff();
    greenLed.turnOff();
    blueLed.turnOff();

    blinkingPin = -1;
    ledStatus = false;
    lastBlink = 0;
  }

  void blinkLed(int pin, int interval) {
    unsigned long actualTime = millis();
    if (blinkingPin != pin) {
      if (blinkingPin != -1) digitalWrite(blinkingPin, LOW);
      blinkingPin = pin;
      ledStatus = true;                  // Turn it ON immediately
      digitalWrite(blinkingPin, HIGH);   // First ON
      lastBlink = actualTime;
      return; // Skip toggle in this cycle
    }
    if (actualTime - lastBlink >= interval) {
      lastBlink = actualTime;
      ledStatus = !ledStatus;
      digitalWrite(pin, ledStatus ? HIGH : LOW);
    }
  }

  void start() {
    Serial.begin(115200);
    Serial.println("Beginning door system...");
    servo.write(0);
    turnOffLeds();
    Serial.println("System initialized correctly");
  }

  void executeAlarmMode(int phase) {
    if (phase >= 1) { 
      Serial.print("Skipped alarm because phase = ");
      Serial.println(phase);
      activeAlarm = false;
      return;
    }
    Serial.println("Executing alarm mode");
    turnOffLeds();
    blinkLed(redLed.getPin(), 200);
    static unsigned long lastMove = 0;
    static int direction = 1;
    static int position = 0;

    if (millis() - lastMove > 100) {
      lastMove = millis();

      position += direction * 45;
      if (position >= 180) {
        position = 180;
        direction = -1;
      } else if (position <= 0) {
        position = 0;
        direction = 1;
      }
      servo.write(position);
      Serial.print("Servo position: ");
      Serial.println(position);
    }

    if (distance > 10 && distance <= 300) {
      Serial.println("Deactivating alarm mode");
      activeAlarm = false;
      turnOffLeds();
      servo.write(0); 
    }
  }

  void update() {
    int newDistance = sensor.getDistanceCm();

    if (newDistance > 0) {
      distance = newDistance;
      Serial.print("Distance: ");
      Serial.println(distance);
    } else {
      Serial.println("Using last distance due to sensor error");
    }

    if (activeAlarm) {
      executeAlarmMode(maxPhase);
      return;
    }

    if (distance > 80 || distance < 0) {
      Serial.println("BLUE MODE: Safe system");
      turnOffLeds();
      blinkLed(blueLed.getPin(), 1000);
      servo.write(0);
      maxPhase = 0; 
    } else if (distance > 50) {
      Serial.println("GREEN MODE: Light approach");
      turnOffLeds();
      blinkLed(greenLed.getPin(), 800);
      int angle = map(distance, 80, 50, 0, 45);
      servo.write(angle);
      maxPhase = max(maxPhase, 1);   
    } else if (distance > 20) {
      Serial.println("YELLOW MODE: Moderate approach");
      turnOffLeds();
      blinkLed(yellowLed.getPin(), 600);
      int angle = map(distance, 50, 20, 45, 90);
      servo.write(angle);
      maxPhase = max(maxPhase, 2);   
    } else if (distance > 10) {
      Serial.println("PRECAUTION MODE: Near the limit");
      turnOffLeds();
      blinkLed(yellowLed.getPin(), 400);
      servo.write(90);
      maxPhase = max(maxPhase, 3);   
    } else if (distance >= 2) {
      if (maxPhase == 0) {
        Serial.println("ALARM MODE ACTIVATED!");
        activeAlarm = true;
        blinkingPin = -1;
      } else {
        Serial.println("Close, but no alarm because phases passed");
        servo.write(90);
      }
    }
    delay(100);
  }

};

// Global objects
UltrasonicSensor sensor;
Servo servomotor;
Led redLed, yellowLed, greenLed, blueLed;
DoorSystem* intelligentDoor;

void setup() {
  redLed.setPin(25);
  yellowLed.setPin(33);
  greenLed.setPin(32);
  blueLed.setPin(14);

  servomotor.attach(13);
  sensor.setEchoPin(26);
  sensor.setTriggerPin(27);
  sensor.begin();  

  intelligentDoor = new DoorSystem(redLed, yellowLed, greenLed, blueLed, sensor, servomotor);
  intelligentDoor->start();
}

void loop() {
  intelligentDoor->update();
}

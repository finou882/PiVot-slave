/*************************************************** 
  PCA9685 Servo Control API Server for Arduino UNO R4 WiFi
  
  HTTP API Endpoints:
  - GET /servo?ch=0&angle=90  : Set servo angle (0-180°)
  - GET /status               : Get system status
  
  MG996R Servo specifications:
  - Pulse width: 1000us (0°) to 2000us (180°)
 ****************************************************/

#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <WiFiS3.h>
#include <WiFiUdp.h>
#include "Arduino_LED_Matrix.h"

// WiFi credentials - CHANGE THESE!
const char* ssid = "Your_SSID";
const char* password = "Your_PASSWORD";

// Motor driver enable flag - SET THIS!
const bool ENABLE_MOTOR = false; // true: Enable TB6612FMG motor control, false: Disable

WiFiServer server(80);
WiFiUDP udp;
ArduinoLEDMatrix matrix;
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();

// MG996R servo specifications
#define SERVOMIN  102 // Minimum pulse length count for MG996R (500us, 0°)
#define SERVOMAX  512 // Maximum pulse length count for MG996R (2500us, 180°)
#define USMIN  500 // Minimum microsecond length for MG996R (0°)
#define USMAX  2500 // Maximum microsecond length for MG996R (180°)
#define SERVO_FREQ 50 // Analog servos run at ~50 Hz updates
#define MAX_CHANNELS 16 // PCA9685 has 16 channels

// TB6612FMG motor driver pins
#define STBY 6     // Standby pin
#define AIN1 4     // Motor A control pin 1
#define AIN2 2     // Motor A control pin 2
#define BIN1 7     // Motor B control pin 1
#define BIN2 8     // Motor B control pin 2
#define PWMA 3     // Motor A speed control (PWM)
#define PWMB 9     // Motor B speed control (PWM)

// Current servo positions (0-180 degrees)
int servoPositions[MAX_CHANNELS];
int currentMotorSpeedA = 100; // Motor A speed (0-255)
int currentMotorSpeedB = 100; // Motor B speed (0-255)

// Motor control functions
void setMotorSpeed(char motor, int speed) {
  if (!ENABLE_MOTOR) return; // Skip if motor disabled
  
  if (speed < 0) speed = 0;
  if (speed > 255) speed = 255;
  
  if (motor == 'A' || motor == 'a') {
    currentMotorSpeedA = speed;
    analogWrite(PWMA, speed);
    Serial.print("Motor A speed set to: ");
    Serial.println(speed);
  } else if (motor == 'B' || motor == 'b') {
    currentMotorSpeedB = speed;
    analogWrite(PWMB, speed);
    Serial.print("Motor B speed set to: ");
    Serial.println(speed);
  }
}

void setMotorSpeedBoth(int speed) {
  setMotorSpeed('A', speed);
  setMotorSpeed('B', speed);
}

void controlMotorA(char direction) {
  if (!ENABLE_MOTOR) return; // Skip if motor disabled
  
  switch (direction) {
    case '0': // Stop
      digitalWrite(AIN1, LOW);
      digitalWrite(AIN2, LOW);
      Serial.println("Motor A: STOP");
      break;
    case '1': // Forward
      digitalWrite(AIN1, HIGH);
      digitalWrite(AIN2, LOW);
      Serial.println("Motor A: FORWARD");
      break;
    case '2': // Backward
      digitalWrite(AIN1, LOW);
      digitalWrite(AIN2, HIGH);
      Serial.println("Motor A: BACKWARD");
      break;
    default:
      Serial.println("Motor A: Invalid command");
      break;
  }
}

void controlMotorB(char direction) {
  if (!ENABLE_MOTOR) return; // Skip if motor disabled
  
  switch (direction) {
    case '0': // Stop
      digitalWrite(BIN1, LOW);
      digitalWrite(BIN2, LOW);
      Serial.println("Motor B: STOP");
      break;
    case '1': // Forward
      digitalWrite(BIN1, LOW);
      digitalWrite(BIN2, HIGH);
      Serial.println("Motor B: FORWARD");
      break;
    case '2': // Backward
      digitalWrite(BIN1, HIGH);
      digitalWrite(BIN2, LOW);
      Serial.println("Motor B: BACKWARD");
      break;
    default:
      Serial.println("Motor B: Invalid command");
      break;
  }
}

void moveMotor(char direction) {
  switch (direction) {
    case ' ': // Stop
      controlMotorA('0');
      controlMotorB('0');
      Serial.println("Motor: STOP");
      break;
    case 'd': // Turn right
      controlMotorA('1');
      controlMotorB('2');
      Serial.println("Motor: RIGHT");
      break;
    case 'a': // Turn left
      controlMotorA('2');
      controlMotorB('1');
      Serial.println("Motor: LEFT");
      break;
    case 'w': // Forward
      controlMotorA('1');
      controlMotorB('1');
      Serial.println("Motor: FORWARD");
      break;
    case 's': // Backward
      controlMotorA('2');
      controlMotorB('2');
      Serial.println("Motor: BACKWARD");
      break;
    default:
      Serial.println("Motor: Invalid command");
      break;
  }
}

// LED Matrix patterns for visual feedback
const uint32_t PATTERN_WIFI[] = {
  0x00E00,
  0x0A8A0,
  0x00400
};

const uint32_t PATTERN_OK[] = {
  0x00001,
  0x20003,
  0x1C000
};

const uint32_t PATTERN_ERROR[] = {
  0x11011,
  0x0A0A0,
  0x04040
};

const uint32_t PATTERN_ACTIVE[] = {
  0x0E0E0,
  0x0E0E0,
  0x0E0E0
};

// Function to set servo angle (0-180 degrees)
void setServoAngle(uint8_t channel, int angle) {
  if (channel >= MAX_CHANNELS) return;
  if (angle < 0) angle = 0;
  if (angle > 180) angle = 180;
  
  // Calculate pulse width
  int pulseWidth = map(angle, 0, 180, USMIN, USMAX);
  pwm.writeMicroseconds(channel, pulseWidth);
  servoPositions[channel] = angle;
  
  Serial.print("CH");
  Serial.print(channel);
  Serial.print(" -> ");
  Serial.print(angle);
  Serial.println("°");
}

void setup() {
  Serial.begin(115200);
  delay(1000); // Wait for serial to stabilize
  
  Serial.println("PCA9685 Servo Control API Server");
  Serial.println("================================");

  // Initialize LED Matrix
  matrix.begin();
  matrix.loadFrame(PATTERN_WIFI);

  // Initialize servo positions to center (90°)
  for (int i = 0; i < MAX_CHANNELS; i++) {
    servoPositions[i] = 90;
  }

  // Initialize motor control pins (only if motor enabled)
  if (ENABLE_MOTOR) {
    pinMode(AIN1, OUTPUT);
    pinMode(AIN2, OUTPUT);
    pinMode(BIN1, OUTPUT);
    pinMode(BIN2, OUTPUT);
    pinMode(PWMA, OUTPUT);
    pinMode(PWMB, OUTPUT);
    setMotorSpeedBoth(100); // Set initial motor speed
    Serial.println("Motor control: ENABLED");
  } else {
    Serial.println("Motor control: DISABLED");
  }

  // Initialize PCA9685
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);
  delay(10);

  // Connect to WiFi
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  
  // Reset WiFi module completely
  WiFi.end();
  delay(1000);
  
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 60) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nWiFi connection failed!");
    Serial.println("Resetting in 3 seconds...");
    matrix.loadFrame(PATTERN_ERROR);
    delay(3000);
    NVIC_SystemReset(); // System reset
  }
  
  Serial.println("\nWiFi connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  
  // mDNS functionality removed - use IP address directly
  Serial.println("Access via IP address only");
  
  // Start server
  server.begin();
  Serial.println("HTTP Server started");
  Serial.println("\nAPI Endpoints:");
  Serial.println("  GET /servo?ch=0&angle=90");
  if (ENABLE_MOTOR) {
    Serial.println("  GET /motor?cmd=w (w:forward, s:backward, a:left, d:right, space:stop)");
    Serial.println("  GET /motorA?dir=1 (0:stop, 1:forward, 2:backward)");
    Serial.println("  GET /motorB?dir=1 (0:stop, 1:forward, 2:backward)");
    Serial.println("  GET /motor/speed?motor=A&value=100 (motor: A/B, value: 0-255)");
  }
  Serial.println("  GET /status");
  
  matrix.loadFrame(PATTERN_OK);
  delay(2000);
}

void loop() {
  WiFiClient client = server.available();
  
  if (client) {
    matrix.loadFrame(PATTERN_ACTIVE);
    Serial.println("New client connected");
    
    String currentLine = "";
    String request = "";
    
    while (client.connected()) {
      if (client.available()) {
        char c = client.read();
        request += c;
        
        if (c == '\n') {
          if (currentLine.length() == 0) {
            // Parse request
            if (request.indexOf("GET /servo?") >= 0) {
              // Extract parameters
              int chIndex = request.indexOf("ch=");
              int angleIndex = request.indexOf("angle=");
              
              if (chIndex >= 0 && angleIndex >= 0) {
                int channel = request.substring(chIndex + 3, request.indexOf('&', chIndex)).toInt();
                int angle = request.substring(angleIndex + 6, request.indexOf(' ', angleIndex)).toInt();
                
                // Set servo
                setServoAngle(channel, angle);
                
                // Send response
                client.println("HTTP/1.1 200 OK");
                client.println("Content-Type: application/json");
                client.println("Connection: close");
                client.println();
                client.print("{\"status\":\"ok\",\"channel\":");
                client.print(channel);
                client.print(",\"angle\":");
                client.print(angle);
                client.println("}");
              } else {
                client.println("HTTP/1.1 400 Bad Request");
                client.println("Content-Type: application/json");
                client.println("Connection: close");
                client.println();
                client.println("{\"status\":\"error\",\"message\":\"Missing parameters\"}");
              }
            }
            else if (request.indexOf("GET /motor?cmd=") >= 0) {
              // Extract motor command
              if (!ENABLE_MOTOR) {
                client.println("HTTP/1.1 503 Service Unavailable");
                client.println("Content-Type: application/json");
                client.println("Connection: close");
                client.println();
                client.println("{\"status\":\"error\",\"message\":\"Motor control disabled\"}");
              } else {
                int cmdIndex = request.indexOf("cmd=");
                if (cmdIndex >= 0) {
                  char cmd = request.charAt(cmdIndex + 4);
                  moveMotor(cmd);
                  
                  // Send response
                  client.println("HTTP/1.1 200 OK");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.print("{\"status\":\"ok\",\"command\":\"");
                  client.print(cmd);
                  client.println("\"}");
                } else {
                  client.println("HTTP/1.1 400 Bad Request");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.println("{\"status\":\"error\",\"message\":\"Missing command\"}");
                }
              }
            }
            else if (request.indexOf("GET /motorA?dir=") >= 0) {
              // Extract motor A direction
              if (!ENABLE_MOTOR) {
                client.println("HTTP/1.1 503 Service Unavailable");
                client.println("Content-Type: application/json");
                client.println("Connection: close");
                client.println();
                client.println("{\"status\":\"error\",\"message\":\"Motor control disabled\"}");
              } else {
                int dirIndex = request.indexOf("dir=");
                if (dirIndex >= 0) {
                  char dir = request.charAt(dirIndex + 4);
                  controlMotorA(dir);
                  
                  // Send response
                  client.println("HTTP/1.1 200 OK");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.print("{\"status\":\"ok\",\"motor\":\"A\",\"direction\":\"");
                  client.print(dir);
                  client.println("\"}");
                } else {
                  client.println("HTTP/1.1 400 Bad Request");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.println("{\"status\":\"error\",\"message\":\"Missing direction\"}");
                }
              }
            }
            else if (request.indexOf("GET /motorB?dir=") >= 0) {
              // Extract motor B direction
              if (!ENABLE_MOTOR) {
                client.println("HTTP/1.1 503 Service Unavailable");
                client.println("Content-Type: application/json");
                client.println("Connection: close");
                client.println();
                client.println("{\"status\":\"error\",\"message\":\"Motor control disabled\"}");
              } else {
                int dirIndex = request.indexOf("dir=");
                if (dirIndex >= 0) {
                  char dir = request.charAt(dirIndex + 4);
                  controlMotorB(dir);
                  
                  // Send response
                  client.println("HTTP/1.1 200 OK");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.print("{\"status\":\"ok\",\"motor\":\"B\",\"direction\":\"");
                  client.print(dir);
                  client.println("\"}");
                } else {
                  client.println("HTTP/1.1 400 Bad Request");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.println("{\"status\":\"error\",\"message\":\"Missing direction\"}");
                }
              }
            }
            else if (request.indexOf("GET /motor/speed?") >= 0) {
              // Extract motor and speed value
              if (!ENABLE_MOTOR) {
                client.println("HTTP/1.1 503 Service Unavailable");
                client.println("Content-Type: application/json");
                client.println("Connection: close");
                client.println();
                client.println("{\"status\":\"error\",\"message\":\"Motor control disabled\"}");
              } else {
                int motorIndex = request.indexOf("motor=");
                int valueIndex = request.indexOf("value=");
                if (motorIndex >= 0 && valueIndex >= 0) {
                  char motor = request.charAt(motorIndex + 6);
                  int speed = request.substring(valueIndex + 6, request.indexOf(' ', valueIndex)).toInt();
                  setMotorSpeed(motor, speed);
                  
                  // Send response
                  client.println("HTTP/1.1 200 OK");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.print("{\"status\":\"ok\",\"motor\":\"");
                  client.print(motor);
                  client.print("\",\"speed\":");
                  client.print(speed);
                  client.println("}");
                } else {
                  client.println("HTTP/1.1 400 Bad Request");
                  client.println("Content-Type: application/json");
                  client.println("Connection: close");
                  client.println();
                  client.println("{\"status\":\"error\",\"message\":\"Missing motor or speed value\"}");
                }
              }
            }
            else if (request.indexOf("GET /status") >= 0) {
              // Send status
              client.println("HTTP/1.1 200 OK");
              client.println("Content-Type: application/json");
              client.println("Connection: close");
              client.println();
              client.print("{\"status\":\"ok\",\"motorEnabled\":");
              client.print(ENABLE_MOTOR ? "true" : "false");
              if (ENABLE_MOTOR) {
                client.print(",\"motorSpeedA\":");
                client.print(currentMotorSpeedA);
                client.print(",\"motorSpeedB\":");
                client.print(currentMotorSpeedB);
              }
              client.print(",\"servos\":[");
              for (int i = 0; i < MAX_CHANNELS; i++) {
                if (i > 0) client.print(",");
                client.print("{\"ch\":");
                client.print(i);
                client.print(",\"angle\":");
                client.print(servoPositions[i]);
                client.print("}");
              }
              client.println("]}");
            }
            else {
              // Send help
              client.println("HTTP/1.1 200 OK");
              client.println("Content-Type: text/html");
              client.println("Connection: close");
              client.println();
              client.println("<!DOCTYPE HTML><html><head><title>Servo API</title></head><body>");
              client.println("<h1>PCA9685 Servo Control API</h1>");
              client.println("<h2>Endpoints:</h2>");
              client.println("<ul>");
              client.println("<li>GET /servo?ch=0&angle=90 - Set servo angle (ch: 0-15, angle: 0-180)</li>");
              if (ENABLE_MOTOR) {
                client.println("<li>GET /motor?cmd=w - Control both motors (w:forward, s:backward, a:left, d:right, space:stop)</li>");
                client.println("<li>GET /motorA?dir=1 - Control motor A (0:stop, 1:forward, 2:backward)</li>");
                client.println("<li>GET /motorB?dir=1 - Control motor B (0:stop, 1:forward, 2:backward)</li>");
                client.println("<li>GET /motor/speed?motor=A&value=100 - Set motor speed (motor: A/B, value: 0-255)</li>");
              }
              client.println("<li>GET /status - Get all servo positions and motor speeds</li>");
              client.println("</ul>");
              client.println("<h2>Examples:</h2>");
              client.println("<ul>");
              client.print("<li><a href='/servo?ch=0&angle=0'>Set CH0 to 0°</a></li>");
              client.print("<li><a href='/servo?ch=0&angle=90'>Set CH0 to 90°</a></li>");
              client.print("<li><a href='/servo?ch=0&angle=180'>Set CH0 to 180°</a></li>");
              if (ENABLE_MOTOR) {
                client.print("<li><a href='/motor?cmd=w'>Motor Forward</a></li>");
                client.print("<li><a href='/motor?cmd=s'>Motor Backward</a></li>");
                client.print("<li><a href='/motor?cmd=a'>Motor Left</a></li>");
                client.print("<li><a href='/motor?cmd=d'>Motor Right</a></li>");
                client.print("<li><a href='/motor?cmd= '>Motor Stop</a></li>");
                client.print("<li><a href='/motorA?dir=1'>Motor A Forward</a></li>");
                client.print("<li><a href='/motorA?dir=0'>Motor A Stop</a></li>");
                client.print("<li><a href='/motorB?dir=1'>Motor B Forward</a></li>");
                client.print("<li><a href='/motorB?dir=0'>Motor B Stop</a></li>");
                client.print("<li><a href='/motor/speed?motor=A&value=150'>Set Motor A Speed to 150</a></li>");
                client.print("<li><a href='/motor/speed?motor=B&value=200'>Set Motor B Speed to 200</a></li>");
              }
              client.print("<li><a href='/status'>View Status</a></li>");
              client.println("</ul></body></html>");
            }
            break;
          } else {
            currentLine = "";
          }
        } else if (c != '\r') {
          currentLine += c;
        }
      }
    }
    
    client.stop();
    Serial.println("Client disconnected");
    matrix.loadFrame(PATTERN_OK);
  }
}
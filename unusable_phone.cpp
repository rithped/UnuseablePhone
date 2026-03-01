#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_HX8357.h>
#include <Adafruit_LSM6DS3TRC.h>
#include <XPT2046_Touchscreen.h>




/* --- Pin Definitions --- */
#define TFT_CS    48
#define TFT_DC    47
#define TFT_RST   46
#define TOUCH_CS  38
#define TFT_BL    42   // Backlight Pin
#define BTN_SEL   0    // Also BUTTON_1
#define BTN_UP    21
#define BTN_DWN   45 




// PWM Settings for Backlight
#define PWM_FREQ  5000
#define PWM_RES   8




/* --- Object Initialization --- */
Adafruit_HX8357 tft = Adafruit_HX8357(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen ts(TOUCH_CS);
Adafruit_LSM6DS3TRC lsm;




const int screenW = 320;
const int screenH = 480;
double brightness = 1;


enum AppState { MENU, KEYBOARD, CLOCK, FLAPPY, BRIGHTNESS, APP5, APP6, APP7 };
AppState currentApp = MENU;




/* --- MENU SCROLL VARIABLES --- */
const char* menuItems[] = {"MESSAGES", "CLOCK", "FLAPPY BIRD", "BRIGHTNESS", "CALCULATOR", "DOOMSCROLL", "MORSE CODE"};
uint16_t menuColors[] = {HX8357_BLUE, HX8357_GREEN, HX8357_YELLOW, HX8357_RED, HX8357_CYAN, HX8357_MAGENTA, HX8357_RED};
const int itemHeight = 130;
const int totalItems = 7;
const int listHeight = totalItems * itemHeight;




int scrollY = 0;        
int lastTouchX = 0;
int startTouchX = 0;
int lastTouchY = 0;     
bool isTouching = false;
const float speedMultiplier = 4.0;




/* --- TIME/DATE VARIABLES --- */
int hr, mn, sc, day, month, year;
int slots[6];
int activeSlot = 0;
unsigned long lastTick = 0;




struct Hand {
float currentAng, velocity, stiffness, friction;
int length;
uint16_t color;
};




Hand hHand = {0, 0, 0.03, 0.90, 55, HX8357_WHITE};
Hand mHand = {0, 0, 0.07, 0.85, 85, HX8357_WHITE};
Hand sHand = {0, 0, 0.20, 0.72, 100, HX8357_RED};




/* --- LOCK SCREEN VARIABLES --- */
int shakeCount = 0;
const int totalShakesNeeded = 5;
const float shakeThreshold = 18.0;
unsigned long lastShakeTime = 0;
const unsigned long shakeTimeout = 1500;
bool isLocked = true;




/* --- BRIGHTNESS VARIABLES --- */
int tapCount = 0;
unsigned long tapTimerStart = 0;
const unsigned long tapInterval = 5000;
int currentBrightness = 128;
bool firstTap = false;




/* --- UPDATED FLAPPY BIRD VARIABLES --- */
const uint16_t SKY_COLOR = HX8357_CYAN;
const uint16_t GROUND_COLOR = 0x4208; // Gray




float birdY = 240.0, birdVel = 0.0;
float oldBirdY = 240.0;
const float gravity = 0.45;




int pipeX = 320, pipeGapY = 200;
int oldPipeX = 320;
const int pipeWidth = 55, gapHeight = 160;
const int pipeSpeed = 5;




int currentScore = 0, highScore = 0;
int oldScore = -1;




/* Trees Structure */
enum TreeType { PINE_REFINED = 0, DECIDUOUS_ROUND = 1, SHRUB_WIDE = 2, TOTAL_TREE_TYPES };
struct Tree {
int x;
TreeType type;
int width;
};
Tree trees[3] = {{60, PINE_REFINED, 50}, {180, DECIDUOUS_ROUND, 60}, {300, SHRUB_WIDE, 70}};
const int treeSpeed = 2;




/* Clouds Structure */
struct Cloud {
int x, y;
int speed;
int type;
int width;
};
Cloud clouds[3] = {{100, 80, 1, 0, 40}, {250, 120, 1, 1, 61}, {40, 180, 1, 2, 73}};




/* --- KEYBOARD VARIABLES --- */
String typedText = "";
float cursorX = 160.0, cursorY = 240.0, prevX = 160.0, prevY = 240.0;
float filterX = 0.0, filterY = 0.0;
const int startY = 300, keyW = 32, keyH = 40;




int sendBtnX = 130, sendBtnY = 150;
const int sendBtnW = 70, sendBtnH = 35;




char keyboard[4][10] = {
{'Q','W','E','R','T','Y','U','I','O','P'},
{'A','S','D','F','G','H','J','K','L','-'},
{'Z','X','C','V','B','N','M',',','.','?'},
{'<','<','<','#','_','_','_','_','_','#'}
};




/* --- VALIDATION & UTILITY FUNCTIONS --- */
bool isValidTime(int s, int v) {
if (s == 0 && v > 2) return false;
if (s == 1 && slots[0] == 2 && v > 3) return false;
if (s == 2 && v > 5) return false;
if (s == 4 && v > 5) return false;
return true;
}




bool isValidDate(int s, int v) {
if (s == 0 && v > 3) return false;
if (s == 1 && slots[0] == 3 && v > 1) return false;
if (s == 1 && slots[0] == 0 && v == 0) return false;
if (s == 2 && v > 1) return false;
if (s == 3 && slots[2] == 1 && v > 2) return false;
if (s == 3 && slots[2] == 0 && v == 0) return false;
return true;
}




void setBacklight(int level) {
currentBrightness = constrain(level, 5, 255);
ledcWrite(TFT_BL, currentBrightness);
}




TS_Point getCalibratedTouch() {
TS_Point p = ts.getPoint();
int x = map(p.x, 600, 3700, 0, screenH);
int y = map(p.y, 600, 3700, 0, screenW);
x = constrain(x, 0, screenH);
y = constrain(y, 0, screenW);
return TS_Point(y, x, p.z);
}




/* --- BOOT UI (TIME/DATE SETUP) --- */
void drawSlot(int index, int val, bool active) {
int x = 15 + (index * 50);
int y = 240;
tft.fillRect(x, y - 50, 45, 100, active ? 0x001F : 0x2104);
tft.drawRect(x, y - 50, 45, 100, dimColor(HX8357_WHITE));
tft.setTextColor(dimColor(HX8357_WHITE));
tft.setTextSize(4);
tft.setCursor(x + 10, y - 15);
tft.print(val);
}




void runSlotEntry(const char* label, const char* format, bool isTime) {
tft.fillScreen(dimColor(HX8357_BLACK));
tft.setCursor(40, 60); tft.setTextSize(2); tft.setTextColor(dimColor(HX8357_WHITE));
tft.print(label);
tft.setCursor(40, 90); tft.print(format);
activeSlot = 0;
for (int i = 0; i < 6; i++) drawSlot(i, slots[i], (i == activeSlot));




while (activeSlot < 6) {
 if (digitalRead(BTN_UP) == LOW) {
   int next = (slots[activeSlot] + 1) % 10;
   if (isTime ? isValidTime(activeSlot, next) : isValidDate(activeSlot, next)) {
     slots[activeSlot] = next;
     drawSlot(activeSlot, slots[activeSlot], true);
   }
   delay(200);
 }
 if (digitalRead(BTN_DWN) == LOW) {
   int next = (slots[activeSlot] == 0) ? 9 : slots[activeSlot] - 1;
   if (isTime ? isValidTime(activeSlot, next) : isValidDate(activeSlot, next)) {
     slots[activeSlot] = next;
     drawSlot(activeSlot, slots[activeSlot], true);
   }
   delay(200);
 }
 if (digitalRead(BTN_SEL) == LOW) {
   drawSlot(activeSlot, slots[activeSlot], false);
   activeSlot++;
   if (activeSlot < 6) drawSlot(activeSlot, slots[activeSlot], true);
   delay(300);
 }
}
}




/* --- LOCK SCREEN & MENU --- */
void drawLockScreen() {
tft.fillScreen(dimColor(dimColor(HX8357_BLACK)));
tft.setTextColor(dimColor(HX8357_WHITE));
tft.setTextSize(3);
tft.setCursor(60, 150);
tft.println("PHONE LOCKED");
tft.setTextSize(2);
tft.setCursor(25, 200);
tft.setTextColor(dimColor(HX8357_YELLOW));
tft.println("Shake 5 times to unlock");
tft.drawRect(60, 250, 200, 30, dimColor(HX8357_WHITE));
}




void updateProgressBar() {
int width = map(shakeCount, 0, totalShakesNeeded, 0, 196);
tft.fillRect(62, 252, width, 26, dimColor(HX8357_GREEN));
}




void drawMenu() {
currentApp = MENU;
tft.fillScreen(dimColor(HX8357_BLACK));
for (int i = 0; i < totalItems; i++) {
 int itemY = (i * itemHeight + scrollY) % listHeight;
 if (itemY < 0) itemY += listHeight;
 int displayY = itemY - itemHeight;




 if (displayY > -itemHeight && displayY < 480) {
   tft.fillRect(20, displayY + 10, 280, 110, dimColor(menuColors[i]));
   tft.drawRect(20, displayY + 10, 280, 110, dimColor(HX8357_WHITE));
   tft.setTextSize(3);
   tft.setTextColor((i == 2 || i == 4) ? dimColor(HX8357_BLACK) : dimColor(HX8357_WHITE));
   tft.setCursor(60, displayY + 50);
   tft.print(menuItems[i]);
 }
}
}




/* =========================================
 APP 5 AND APP 6 PLUG & PLAY TEMPLATES
 ========================================= */




/* --- APP 5: BAD UI CALCULATOR VARIABLES --- */
// Swapped 'C' for a second '=' so there are two chances to find the equals sign
char cardLabels[16] = {'0','1','2','3','4','5','6','7','8','9','+','-','*','/','=','='};
int cardOrder[16];
bool cardRevealed[16];
String calcDisplay = "";
long currentTotal = 0;
char lastOp = ' ';
bool newNumberEntry = true;
bool needsReset = false; // Flag to force a reshuffle on the next tap




const int cardW = 60;
const int cardH = 70;
const int padX = 16;
const int padY = 15;
const int gridStartX = 16;
const int gridStartY = 120;




void drawCardFace(int index, bool faceUp, uint16_t borderColor = HX8357_WHITE) {
int col = index % 4;
int row = index / 4;
int x = gridStartX + (col * (cardW + padX));
int y = gridStartY + (row * (cardH + padY));




if (faceUp) {
  tft.fillRect(x, y, cardW, cardH, HX8357_WHITE);
  tft.drawRect(x, y, cardW, cardH, borderColor);
  tft.setTextColor(HX8357_BLACK);
  tft.setTextSize(3);
  tft.setCursor(x + 20, y + 25);
  tft.print(cardLabels[cardOrder[index]]);
} else {
  tft.fillRect(x, y, cardW, cardH, 0x2104);
  tft.drawRect(x, y, cardW, cardH, borderColor);
  tft.setTextColor(HX8357_WHITE);
  tft.setTextSize(2);
  tft.setCursor(x + 25, y + 25);
  tft.print("?");
}
}




void animateShuffle() {
for (int i = 0; i < 16; i++) {
  cardRevealed[i] = false;
  drawCardFace(i, false);
  delay(20);
}
delay(150);




for (int i = 15; i > 0; i--) {
  int j = random(0, i + 1);
  if (i != j) {
    drawCardFace(i, false, HX8357_RED);
    drawCardFace(j, false, HX8357_RED);
    delay(80);
  
    int temp = cardOrder[i];
    cardOrder[i] = cardOrder[j];
    cardOrder[j] = temp;




    drawCardFace(i, false, HX8357_WHITE);
    drawCardFace(j, false, HX8357_WHITE);
  }
}
}




void updateCalcDisplay() {
// Draw the main text display (narrower now)
tft.fillRect(10, 30, 220, 60, HX8357_BLACK);
tft.drawRect(10, 30, 220, 60, HX8357_WHITE);
tft.setTextColor(HX8357_GREEN);
tft.setTextSize(3);
tft.setCursor(20, 50);
tft.print(calcDisplay);




// Draw the permanent CLEAR button next to it
tft.fillRect(240, 30, 70, 60, dimColor(HX8357_RED));
tft.drawRect(240, 30, 70, 60, dimColor(HX8357_WHITE));
tft.setTextColor(dimColor(HX8357_WHITE));
tft.setTextSize(2);
tft.setCursor(252, 52);
tft.print("CLR");
}
void animateAppOpen(int yPos, uint16_t color) {
// Expands a rectangle outward from the tapped menu item
for (int h = 10; h <= 480; h += 40) {
  int currentY = yPos - (h / 2);
  if (currentY < 0) currentY = 0;
  tft.fillRect(0, currentY, 320, h, dimColor(color));
  delay(10);
}
tft.fillScreen(dimColor(color)); // Guarantee the screen is fully filled at the end
}




void resetCalcData() {
calcDisplay = "0";
currentTotal = 0;
lastOp = ' ';
newNumberEntry = true;
needsReset = false;
updateCalcDisplay();
animateShuffle();
}




void setupApp5() {
tft.fillScreen(dimColor(HX8357_BLACK));
for (int i = 0; i < 16; i++) cardOrder[i] = i;
 calcDisplay = "0";
currentTotal = 0;
lastOp = ' ';
newNumberEntry = true;
needsReset = false;
updateCalcDisplay();




// Show them all briefly at startup
for (int i = 0; i < 16; i++) {
  cardRevealed[i] = true;
  drawCardFace(i, true);
}
delay(2000);
animateShuffle();
}




void runApp5() {
if (ts.touched() && !isTouching) {
  isTouching = true;
  TS_Point p = getCalibratedTouch();
   // Check if the physical CLR button was tapped
  if (p.x >= 240 && p.x <= 310 && p.y >= 30 && p.y <= 90) {
      resetCalcData();
      return;
  }




  // Check if a card was tapped
  for (int i = 0; i < 16; i++) {
    int col = i % 4;
    int row = i / 4;
    int x = gridStartX + (col * (cardW + padX));
    int y = gridStartY + (row * (cardH + padY));
  
    if (p.x >= x && p.x <= x + cardW && p.y >= y && p.y <= y + cardH) {
    
      // If a calculation was recently finished, reshuffle before starting the next one!
      if (needsReset) {
          resetCalcData();
          return;
      }




      if (!cardRevealed[i]) {
        cardRevealed[i] = true;
        drawCardFace(i, true);
      
        char val = cardLabels[cardOrder[i]];
      
        if (val >= '0' && val <= '9') {
          if (newNumberEntry) { calcDisplay = String(val); newNumberEntry = false; }
          else { calcDisplay += val; }
        }
        else if (val == '+' || val == '-' || val == '*' || val == '/') {
          long currentVal = calcDisplay.toInt();
          if (lastOp == '+') currentTotal += currentVal;
          else if (lastOp == '-') currentTotal -= currentVal;
          else if (lastOp == '*') currentTotal *= currentVal;
          else if (lastOp == '/') { if(currentVal != 0) currentTotal /= currentVal; }
          else currentTotal = currentVal;
        
          lastOp = val;
          newNumberEntry = true;
          calcDisplay = String(currentTotal) + " " + val;
        }
        else if (val == '=') {
          long currentVal = calcDisplay.toInt();
          if (lastOp == '+') currentTotal += currentVal;
          else if (lastOp == '-') currentTotal -= currentVal;
          else if (lastOp == '*') currentTotal *= currentVal;
          else if (lastOp == '/') { if(currentVal != 0) currentTotal /= currentVal; }
          else currentTotal = currentVal;
        
          calcDisplay = String(currentTotal);
          lastOp = ' ';
          newNumberEntry = true;
          needsReset = true; // Flag that the next tap should trigger a full reset/reshuffle
        }
      
        updateCalcDisplay();
      }
    }
  }
} else if (!ts.touched()) {
  isTouching = false;
}




if (digitalRead(BTN_DWN) == LOW || digitalRead(BTN_SEL) == LOW) {
    delay(300);
    animateAppClose();
    delay(300);
}
}




/* --- APP 6: BOUNCING unPhone VARIABLES --- */
float clockX = 100, clockY = 100;
float clockVelX = 2.0, clockVelY = 1.5;
int clockW = 126; // Exact width of "unPhone" at text size 3
int clockH = 24;
uint32_t lastClockTick = 0;
uint16_t clockColor = HX8357_YELLOW;




void setupApp6() {
tft.fillScreen(HX8357_BLACK);
clockX = random(10, 150);
clockY = random(10, 300);
lastClockTick = millis();
}




void runApp6() {
// Keep the system time ticking forward secretly in the background
if (millis() - lastClockTick >= 1000) {
  sc++;
  if (sc > 59) { sc = 0; mn++; }
  if (mn > 59) { mn = 0; hr++; }
  if (hr > 23) { hr = 0; }
  lastClockTick = millis();
}




int oldX = (int)clockX;
int oldY = (int)clockY;




clockX += clockVelX;
clockY += clockVelY;




// Perfect Bounce Logic
if (clockX <= 0) {
  clockX = 0; clockVelX = abs(clockVelX); clockColor = random(0x1111, 0xFFFF);
} else if (clockX + clockW >= 320) {
  clockX = 320 - clockW; clockVelX = -abs(clockVelX); clockColor = random(0x1111, 0xFFFF);
}




if (clockY <= 0) {
  clockY = 0; clockVelY = abs(clockVelY); clockColor = random(0x1111, 0xFFFF);
} else if (clockY + clockH >= 480) {
  clockY = 480 - clockH; clockVelY = -abs(clockVelY); clockColor = random(0x1111, 0xFFFF);
}




int newX = (int)clockX;
int newY = (int)clockY;




// Dirty Pixel Refresh
if (oldX != newX || oldY != newY) {
  int diffX = newX - oldX;
  int diffY = newY - oldY;
   if (diffX > 0) tft.fillRect(oldX, oldY, diffX, clockH, dimColor(HX8357_BLACK));
  else if (diffX < 0) tft.fillRect(newX + clockW, oldY, -diffX, clockH, dimColor(HX8357_BLACK));
   if (diffY > 0) tft.fillRect(newX, oldY, clockW, diffY, dimColor(HX8357_BLACK));
  else if (diffY < 0) tft.fillRect(newX, newY + clockH, clockW, -diffY, dimColor(HX8357_BLACK));




  tft.setTextColor(clockColor, dimColor(HX8357_BLACK));
  tft.setTextSize(3);
  tft.setCursor(newX, newY);
  tft.print("unPhone");
}




delay(10);




// Exit condition
if (digitalRead(BTN_DWN) == LOW || ts.touched()) {
    delay(300); animateAppClose(); delay(300);
}
}




/* --- APP 7: MORSE MESSENGER VARIABLES --- */
String morseInput = "";
String translatedText = "";
uint32_t btnPressTime = 0;
uint32_t btnReleaseTime = 0;
bool isPressingBtn = false;




// Extremely condensed dictionary for bad UI purposes
char decodeMorse(String m) {
if(m == ".-") return 'A';   if(m == "-...") return 'B'; if(m == "-.-.") return 'C';
if(m == "-..") return 'D';  if(m == ".") return 'E';    if(m == "..-.") return 'F';
if(m == "--.") return 'G';  if(m == "....") return 'H'; if(m == "..") return 'I';
if(m == ".---") return 'J'; if(m == "-.-") return 'K';  if(m == ".-..") return 'L';
if(m == "--") return 'M';   if(m == "-.") return 'N';   if(m == "---") return 'O';
if(m == ".--.") return 'P'; if(m == "--.-") return 'Q'; if(m == ".-.") return 'R';
if(m == "...") return 'S';  if(m == "-") return 'T';    if(m == "..-") return 'U';
if(m == "...-") return 'V'; if(m == ".--") return 'W';  if(m == "-..-") return 'X';
if(m == "-.--") return 'Y'; if(m == "--..") return 'Z';
return '?'; // If you typo, you get a question mark. Brutal.
}




void setupApp7() {
tft.fillScreen(dimColor(HX8357_BLACK));
morseInput = "";
translatedText = "";
isPressingBtn = false;
btnReleaseTime = millis();
 tft.setTextColor(dimColor(HX8357_WHITE));
tft.setTextSize(2);
tft.setCursor(10, 20);
tft.print("Morse Messenger");
 tft.setTextSize(1);
tft.setCursor(10, 50);
tft.print("Tap BTN_SEL to type.");
tft.setCursor(10, 65);
tft.print("Wait 1s for letter. Wait 3s to clear.");
}




void drawMorseUI() {
tft.fillRect(0, 100, 320, 380, dimColor(HX8357_BLACK)); // Clear dirty pixels
 tft.setTextSize(4);
tft.setTextColor(dimColor(HX8357_CYAN));
tft.setCursor(10, 150);
tft.print(morseInput);
 tft.setTextColor(dimColor(HX8357_GREEN));
tft.setCursor(10, 250);
tft.print(translatedText);
}




void runApp7() {
bool btnState = (digitalRead(BTN_SEL) == LOW);
uint32_t now = millis();




// Button State Machine
if (btnState && !isPressingBtn) {
  isPressingBtn = true;
  btnPressTime = now;
}
else if (!btnState && isPressingBtn) {
  isPressingBtn = false;
  uint32_t duration = now - btnPressTime;
  btnReleaseTime = now;




  if (duration < 250) morseInput += "."; // Short tap
  else morseInput += "-";                // Long press
  drawMorseUI();
}




// Logic while button is NOT being pressed
if (!isPressingBtn) {
  uint32_t idleTime = now - btnReleaseTime;
   // 1 Second Pause: Process the letter
  if (morseInput.length() > 0 && idleTime > 1000 && idleTime < 3000) {
    translatedText += decodeMorse(morseInput);
    morseInput = "";
    btnReleaseTime = now; // Reset timer so it doesn't loop
    drawMorseUI();
  }
   // 3 Second Pause: Auto-send and clear
  if (translatedText.length() > 0 && idleTime > 3000) {
     tft.fillRect(0, 100, 320, 380, dimColor(HX8357_BLACK));
     tft.setTextColor(dimColor(HX8357_RED));
     tft.setCursor(10, 200);
     tft.print("MESSAGE SENT:");
   
     tft.setCursor(10, 250);
     tft.setTextColor(dimColor(HX8357_GREEN));
     tft.print(translatedText);
   
     delay(2000); // Punish them with a wait
     translatedText = "";
     morseInput = "";
     btnReleaseTime = millis();
     drawMorseUI();
  }
}




// Exit condition: Touch Screen or Down Button
if (digitalRead(BTN_DWN) == LOW || ts.touched()) {
    delay(300);
    animateAppClose();
    delay(300);
}
}






/* --- CLOCK APP --- */
void updatePhysics(Hand &h, float target) {
float delta = target - h.currentAng;
while (delta < -PI) delta += 2 * PI;
while (delta > PI) delta -= 2 * PI;
h.velocity = (h.velocity + (delta * h.stiffness)) * h.friction;
h.currentAng += h.velocity;
}




void animateAppClose() {
int steps = 5;
int stripHeight = screenH / steps;
 for (int i = 1; i <= steps; i++) {
  tft.fillRect(0, 0, screenW, stripHeight * i, dimColor(HX8357_BLACK));
}
 drawMenu();
}




void runClock() {
sensors_event_t accel, gyro, temp;
lsm.getEvent(&accel, &gyro, &temp);




tft.drawLine(160, 240, 160+sin(hHand.currentAng)*hHand.length, 240-cos(hHand.currentAng)*hHand.length, 0);
tft.drawLine(160, 240, 160+sin(mHand.currentAng)*mHand.length, 240-cos(mHand.currentAng)*mHand.length, 0);
tft.drawLine(160, 240, 160+sin(sHand.currentAng)*sHand.length, 240-cos(sHand.currentAng)*sHand.length, 0);




tft.drawCircle(160, 240, 120, dimColor(HX8357_WHITE));




if (millis() - lastTick >= 1000) {
 sc++;
 if (sc >= 60) { sc = 0; mn++; if (mn >= 60) { mn = 0; hr++; if (hr >= 24) hr = 0; } }
 lastTick = millis();
}




float tH = (hr % 12) * 30 * PI / 180 + (mn * 0.5 * PI / 180);
float tM = mn * 6 * PI / 180;
float tS = sc * 6 * PI / 180;




if (accel.acceleration.z < 10.0) {
 float gx = accel.acceleration.x;
 float gy = accel.acceleration.y;
 float gz = accel.acceleration.z;
 float g = atan2(-gy, gx) + (PI / 2);
 float tiltStrength = constrain(abs(gz) / 9.81, 0.0, 1.0);
 float speedFactor = 1.0 - tiltStrength;




 hHand.stiffness = 0.01 + (0.08 * speedFactor);
 mHand.stiffness = 0.02 + (0.12 * speedFactor);
 sHand.stiffness = 0.05 + (0.25 * speedFactor);
 tH = tM = tS = g;
}




updatePhysics(hHand, tH);
updatePhysics(mHand, tM);
updatePhysics(sHand, tS);




tft.drawLine(160, 240, 160+sin(hHand.currentAng)*hHand.length, 240-cos(hHand.currentAng)*hHand.length, dimColor(hHand.color));
tft.drawLine(160, 240, 160+sin(mHand.currentAng)*mHand.length, 240-cos(mHand.currentAng)*mHand.length, dimColor(mHand.color));
tft.drawLine(160, 240, 160+sin(sHand.currentAng)*sHand.length, 240-cos(sHand.currentAng)*sHand.length, dimColor(sHand.color));
tft.fillCircle(160, 240, 5, dimColor(HX8357_WHITE));




if (digitalRead(BTN_DWN) == LOW || digitalRead(BTN_SEL) == LOW) {
delay(200);
animateAppClose();
delay(300);
}
}




/* --- KEYBOARD APP --- */
void drawSendButton() {
tft.fillRect(sendBtnX, sendBtnY, sendBtnW, sendBtnH, dimColor(HX8357_GREEN));
tft.drawRect(sendBtnX, sendBtnY, sendBtnW, sendBtnH, dimColor(HX8357_WHITE));
tft.setTextColor(dimColor(HX8357_BLACK));
tft.setTextSize(2);
tft.setCursor(sendBtnX + 10, sendBtnY + 10);
tft.print("SEND");
}




void handleKeyPress(char key) {
if (key == '<') { typedText = ""; }
else if (key == '_') { typedText += " "; }
else if (key == '#') { return; }
else { typedText += key; }




tft.fillRect(0, 0, 320, 50, dimColor(HX8357_BLACK));
tft.setCursor(10, 20);
tft.setTextColor(dimColor(HX8357_WHITE));
tft.setTextSize(2);
tft.print(typedText);
}




void drawKey(int r, int c) {
int x = c * keyW;
int y = startY + (r * keyH);
char key = keyboard[r][c];




if (key == '#') {
  tft.fillRect(x, y, keyW, keyH, dimColor(HX8357_BLACK));
  return;
}




uint16_t btnColor = 0x2104;
if (key == '<') btnColor = 0x8000;
if (key == '_') btnColor = 0x000F;




tft.fillRect(x, y, keyW, keyH, btnColor);




tft.drawFastHLine(x, y, keyW, dimColor(HX8357_WHITE));
tft.drawFastHLine(x, y + keyH - 1, keyW, dimColor(HX8357_WHITE));




if (c == 0 || keyboard[r][c-1] != key) tft.drawFastVLine(x, y, keyH, dimColor(HX8357_WHITE));
if (c == 9 || keyboard[r][c+1] != key) tft.drawFastVLine(x + keyW - 1, y, keyH, dimColor(HX8357_WHITE));




tft.setTextColor(dimColor(HX8357_WHITE));
if (c == 0 || keyboard[r][c-1] != key) {
  tft.setCursor(x + 5, y + (keyH/2) - 5);
  if (key == '<') { tft.setCursor(x + 18, y + (keyH/2) - 5); tft.print("CLEAR"); }
  else if (key == '_') { tft.setCursor(x + 50, y + (keyH/2) - 5); tft.print("SPACE"); }
  else tft.print(key);
}
}




void setupKeyboard() {
tft.fillScreen(dimColor(HX8357_BLACK));
typedText = "";
cursorX = 160.0; cursorY = 240.0;
prevX = 160.0; prevY = 240.0;
filterX = 0.0; filterY = 0.0;




sendBtnX = 130; sendBtnY = 150;
drawSendButton();
for (int r = 0; r < 4; r++) {
 for (int c = 0; c < 10; c++) drawKey(r, c);
}
}




void runKeyboard() {
sensors_event_t accel, gyro, temp;
lsm.getEvent(&accel, &gyro, &temp);




float sensitivity = 4.5;
float smoothing = 0.15;
float deadzone = 0.4;




filterX = filterX + (accel.acceleration.x - filterX) * smoothing;
filterY = filterY + (accel.acceleration.y - filterY) * smoothing;




if (abs(filterX) > deadzone) cursorX = constrain(cursorX + (filterX * sensitivity), 5, 315);
if (abs(filterY) > deadzone) cursorY = constrain(cursorY - (filterY * sensitivity), 5, 475);




if (cursorX + 6 > sendBtnX && cursorX - 6 < sendBtnX + sendBtnW &&
    cursorY + 6 > sendBtnY && cursorY - 6 < sendBtnY + sendBtnH) {
    tft.fillRect(sendBtnX, sendBtnY, sendBtnW, sendBtnH, dimColor(HX8357_BLACK));
    sendBtnX = random(10, 240);
    sendBtnY = random(60, 250);
    drawSendButton();
}




int currR = ((int)cursorY - startY) / keyH;
int currC = (int)cursorX / keyW;




if ((int)cursorX != (int)prevX || (int)cursorY != (int)prevY) {
  uint16_t eraseColor = dimColor(HX8357_BLACK);
  int pR = ((int)prevY - startY) / keyH;
  int pC = (int)prevX / keyW;
  if (prevY >= startY && pR >= 0 && pR < 4 && pC >= 0 && pC < 10) {
      char k = keyboard[pR][pC];
      if (k == '<') eraseColor = 0x8000;
      else if (k == '_') eraseColor = 0x000F;
      else if (k == '#') eraseColor = dimColor(HX8357_BLACK);
      else eraseColor = 0x2104;
  }
  tft.fillCircle((int)prevX, (int)prevY, 6, dimColor(eraseColor));




  bool wideRedrawn[2] = {false, false};
  for (int r = 0; r < 4; r++) {
      for (int c = 0; c < 10; c++) {
          int kX = c * keyW;
          int kY = startY + r * keyH;
        
          bool oldTouch = (prevX + 7 >= kX && prevX - 7 <= kX + keyW &&
                           prevY + 7 >= kY && prevY - 7 <= kY + keyH);
                         
          bool newTouch = (cursorX + 7 >= kX && cursorX - 7 <= kX + keyW &&
                           cursorY + 7 >= kY && cursorY - 7 <= kY + keyH);




          if (oldTouch && !newTouch) {
              char k = keyboard[r][c];
              if (k == '<' || k == '_') {
                  int wIdx = (k == '<') ? 0 : 1;
                  if (!wideRedrawn[wIdx]) {
                      bool wideTouch = false;
                      for (int ic = 0; ic < 10; ic++) {
                          if (keyboard[r][ic] == k) {
                              int ikX = ic * keyW;
                              if (cursorX + 7 >= ikX && cursorX - 7 <= ikX + keyW &&
                                  cursorY + 7 >= kY && cursorY - 7 <= kY + keyH) {
                                  wideTouch = true; break;
                              }
                          }
                      }
                      if (!wideTouch) {
                          for (int ic = 0; ic < 10; ic++) {
                              if (keyboard[r][ic] == k) drawKey(r, ic);
                          }
                          wideRedrawn[wIdx] = true;
                      }
                  }
              } else if (k != '#') {
                  drawKey(r, c);
              }
          }
      }
  }




  bool oldTextTouch = (prevY - 7 < 50);
  bool newTextTouch = (cursorY - 7 < 50);
  if (oldTextTouch && !newTextTouch) {
      tft.fillRect(0, 0, 320, 50, dimColor(HX8357_BLACK));
      tft.setCursor(10, 20);
      tft.setTextColor(dimColor(HX8357_WHITE));
      tft.setTextSize(2);
      tft.print(typedText);
  }




  tft.fillCircle((int)cursorX, (int)cursorY, 6, dimColor(HX8357_CYAN));
  prevX = cursorX;
  prevY = cursorY;
}
 if (digitalRead(BTN_SEL) == LOW) {
  if (currR >= 0 && currR < 4 && currC >= 0 && currC < 10 && cursorY >= startY) {
    handleKeyPress(keyboard[currR][currC]);
    delay(300);
  }
}




if (digitalRead(BTN_DWN) == LOW) {
  delay(200);
  animateAppClose();
  delay(300);
  return;
}
}




/* --- FLAPPY DRAW FUNCTIONS --- */




/* Draw TALLER, varied trees! Note: x is the strict left edge now */
void drawSpecificTree(int x, TreeType type) {
if (x < -100 || x > 320) return;
int groundY = 440;




switch (type) {
  case PINE_REFINED: // Width 50
    tft.fillRect(x + 21, groundY - 70, 8, 70, dimColor(0x5A44)); // Tall trunk
    tft.fillTriangle(x, groundY - 20, x + 25, groundY - 80, x + 50, groundY - 20, dimColor(0x03E0));
    tft.fillTriangle(x + 5, groundY - 50, x + 25, groundY - 110, x + 45, groundY - 50, dimColor(0x07E0));
    break;
  case DECIDUOUS_ROUND: // Width 60
    tft.fillRect(x + 26, groundY - 60, 8, 60, dimColor(0x5A44)); // Medium tall trunk
    tft.fillCircle(x + 30, groundY - 60, 25, dimColor(0x03E0));
    tft.fillCircle(x + 15, groundY - 80, 20, dimColor(0x07E0));
    tft.fillCircle(x + 45, groundY - 80, 20, dimColor(0x07E0));
    tft.fillCircle(x + 30, groundY - 100, 25, dimColor(0x07E0));
    break;
  case SHRUB_WIDE: // Width 70
    tft.fillRect(x + 31, groundY - 40, 8, 40, dimColor(0x5A44)); // Short thick trunk
    tft.fillCircle(x + 35, groundY - 30, 20, dimColor(0x03E0));
    tft.fillCircle(x + 15, groundY - 25, 15, dimColor(0x03E0));
    tft.fillCircle(x + 55, groundY - 25, 15, dimColor(0x03E0));
    tft.fillCircle(x + 20, groundY - 45, 20, dimColor(0x07E0));
    tft.fillCircle(x + 50, groundY - 45, 20, dimColor(0x07E0));
    tft.fillCircle(x + 35, groundY - 60, 18, dimColor(0x07E0));
    break;
}
}




void drawCloud(int x, int y, int type) {
if (x < -100 || x > 320) return;
uint16_t cloudColor = dimColor(HX8357_WHITE);
 switch (type) {
  case 0: // standard fluff
    tft.fillCircle(x, y, 15, cloudColor);
    tft.fillCircle(x + 12, y - 6, 12, cloudColor);
    tft.fillCircle(x + 12, y + 6, 12, cloudColor);
    tft.fillCircle(x + 24, y, 15, cloudColor);
    break;
  case 1: // big fluff
    tft.fillCircle(x, y, 20, cloudColor);
    tft.fillCircle(x + 18, y - 10, 18, cloudColor);
    tft.fillCircle(x + 18, y + 10, 18, cloudColor);
    tft.fillCircle(x + 40, y, 20, cloudColor);
    tft.fillCircle(x + 25, y, 18, cloudColor);
    break;
  case 2: // long wispy
    tft.fillCircle(x, y, 12, cloudColor);
    tft.fillCircle(x + 15, y, 15, cloudColor);
    tft.fillCircle(x + 35, y, 15, cloudColor);
    tft.fillCircle(x + 50, y, 12, cloudColor);
    tft.fillCircle(x + 62, y, 10, cloudColor);
    break;
}
}




/* Highly optimized Bird to reduce TFT flickering */
void drawFastBird(int y) {
// Orange Body
tft.fillCircle(80, y, 12, 0xFD20);
// Belly Highlight
tft.fillCircle(80, y + 4, 8, dimColor(HX8357_YELLOW));
// Eye
tft.fillCircle(86, y - 4, 3, dimColor(HX8357_WHITE));
tft.drawPixel(87, y - 4, dimColor(HX8357_BLACK));
// White Wing Shape
tft.fillRoundRect(70, y - 2, 12, 6, 2, dimColor(HX8357_WHITE));
// Red Beak
tft.fillTriangle(89, y - 2, 89, y + 4, 102, y + 2, dimColor(HX8357_RED));
}




void setupFlappy() {
tft.fillScreen(dimColor(SKY_COLOR));
tft.fillRect(0, 440, 320, 40, dimColor(GROUND_COLOR)); // Ground
birdY = 240.0; oldBirdY = 240.0; birdVel = 0;
pipeX = 320; oldPipeX = 320;
currentScore = 0; oldScore = -1;




randomSeed(analogRead(0));
for (int i = 0; i < 3; i++) {
 trees[i].type = (TreeType)random(0, TOTAL_TREE_TYPES);
 trees[i].x = 60 + i * 120;
 if (trees[i].type == PINE_REFINED) trees[i].width = 50;
 else if (trees[i].type == DECIDUOUS_ROUND) trees[i].width = 60;
 else if (trees[i].type == SHRUB_WIDE) trees[i].width = 70;




 clouds[i].x = 40 + i * 110 + random(0, 50);
 clouds[i].y = 60 + i * 60 + random(0, 30);
 clouds[i].type = random(0, 3);
 clouds[i].speed = 1;
 if (clouds[i].type == 0) clouds[i].width = 40;
 else if (clouds[i].type == 1) clouds[i].width = 61;
 else if (clouds[i].type == 2) clouds[i].width = 73;
}
/* Initial full drawing layer draw: Clouds -> Trees -> Pipes -> Bird */
for (int i = 0; i < 3; i++) drawCloud(clouds[i].x, clouds[i].y, clouds[i].type);
for (int i = 0; i < 3; i++) drawSpecificTree(trees[i].x, trees[i].type);




tft.fillRect(pipeX, 0, 4, pipeGapY, dimColor(0x0400));
tft.fillRect(pipeX + 4, 0, pipeWidth - 8, pipeGapY, dimColor(HX8357_GREEN));
tft.fillRect(pipeX + pipeWidth - 4, 0, 4, pipeGapY, dimColor(0x0400));
tft.fillRect(pipeX, pipeGapY + gapHeight, 4, 440 - (pipeGapY + gapHeight), dimColor(0x0400));
tft.fillRect(pipeX + 4, pipeGapY + gapHeight, pipeWidth - 8, 440 - (pipeGapY + gapHeight), dimColor(HX8357_GREEN));
tft.fillRect(pipeX + pipeWidth - 4, pipeGapY + gapHeight, 4, 440 - (pipeGapY + gapHeight), dimColor(0x0400));




drawFastBird((int)birdY);
}




void runFlappy() {
// 1. ERASE ALL TRAILING EDGES FIRST (With Sky Color)
int birdDiff = abs((int)birdY - (int)oldBirdY);
if (birdDiff > 0) {
  if (birdY > oldBirdY) tft.fillRect(65, (int)oldBirdY - 14, 42, birdDiff + 2, dimColor(SKY_COLOR));
  else tft.fillRect(65, (int)birdY + 14, 42, birdDiff + 2, dimColor(SKY_COLOR));
}




for(int i=0; i<3; i++) tft.fillRect(trees[i].x + trees[i].width, 320, treeSpeed + 2, 120, dimColor(SKY_COLOR));
for(int i=0; i<3; i++) tft.fillRect(clouds[i].x + clouds[i].width, clouds[i].y - 30, clouds[i].speed + 2, 60, dimColor(SKY_COLOR));




// Erase the old tail of the pipe
if (pipeX != 320) {
  tft.fillRect(pipeX + pipeWidth, 0, pipeSpeed, pipeGapY, dimColor(SKY_COLOR));
  tft.fillRect(pipeX + pipeWidth, pipeGapY + gapHeight, pipeSpeed, 440 - (pipeGapY + gapHeight), dimColor(SKY_COLOR));
}




// 2. UPDATE POSITIONS
birdVel += gravity;
oldBirdY = birdY;
birdY += birdVel;
if (ts.touched()) birdVel = -6.5;




for(int i=0; i<3; i++) {
  trees[i].x -= treeSpeed;
  if (trees[i].x <= -trees[i].width) {
    tft.fillRect(0, 320, treeSpeed + 5, 120, SKY_COLOR);
    trees[i].x = 320;
    trees[i].type = (TreeType)random(0, TOTAL_TREE_TYPES);
    trees[i].width = (trees[i].type == PINE_REFINED) ? 50 : (trees[i].type == DECIDUOUS_ROUND) ? 60 : 70;
  }
}




for(int i=0; i<3; i++) {
  clouds[i].x -= clouds[i].speed;
  if (clouds[i].x <= -clouds[i].width) {
    tft.fillRect(0, clouds[i].y - 30, clouds[i].speed + 5, 60, SKY_COLOR);
    clouds[i].x = 320;
    clouds[i].y = 60 + random(0, 150);
    clouds[i].type = random(0, 3);
    clouds[i].width = (clouds[i].type == 0) ? 40 : (clouds[i].type == 1) ? 61 : 73;
  }
}




oldPipeX = pipeX;
pipeX -= pipeSpeed;
if (pipeX <= -pipeWidth) {
  // Brutal wipe of just the remaining left sliver to prevent lines
  tft.fillRect(0, 0, pipeSpeed + 4, 440, dimColor(SKY_COLOR));
  pipeX = 320;
  pipeGapY = random(80, 240);
  currentScore++;
  if(currentScore > highScore) highScore = currentScore;
}




// 3. DRAW NEW POSITIONS IN STRICT Z-ORDER
for (int i = 0; i < 3; i++) drawCloud(clouds[i].x, clouds[i].y, clouds[i].type);
for (int i = 0; i < 3; i++) drawSpecificTree(trees[i].x, trees[i].type);




// ADVANCED DIRTY PIXEL PIPE RENDERING
if (pipeX == 320) {
  // Draw full pipe once when it resets
  tft.fillRect(pipeX, 0, 4, pipeGapY, dimColor(0x0400));
  tft.fillRect(pipeX + 4, 0, pipeWidth - 8, pipeGapY, dimColor(HX8357_GREEN));
  tft.fillRect(pipeX + pipeWidth - 4, 0, 4, pipeGapY, dimColor(0x0400));
   tft.fillRect(pipeX, pipeGapY + gapHeight, 4, 440 - (pipeGapY + gapHeight), dimColor(0x0400));
  tft.fillRect(pipeX + 4, pipeGapY + gapHeight, pipeWidth - 8, 440 - (pipeGapY + gapHeight), dimColor(HX8357_GREEN));
  tft.fillRect(pipeX + pipeWidth - 4, pipeGapY + gapHeight, 4, 440 - (pipeGapY + gapHeight), dimColor(0x0400));
} else {
  // Top Pipe shifted drawing
  tft.fillRect(pipeX + pipeWidth - 4, 0, 4, pipeGapY, dimColor(0x0400)); // New right border
  tft.fillRect(pipeX + 4, 0, pipeSpeed, pipeGapY, dimColor(HX8357_GREEN)); // New leading green body
  tft.fillRect(pipeX, 0, 4, pipeGapY, 0x0400); // New left border
   // Bottom Pipe shifted drawing
  tft.fillRect(pipeX + pipeWidth - 4, pipeGapY + gapHeight, 4, 440 - (pipeGapY + gapHeight), dimColor(0x0400));
  tft.fillRect(pipeX + 4, pipeGapY + gapHeight, pipeSpeed, 440 - (pipeGapY + gapHeight), dimColor(HX8357_GREEN));
  tft.fillRect(pipeX, pipeGapY + gapHeight, 4, 440 - (pipeGapY + gapHeight), dimColor(0x0400));
}




drawFastBird((int)birdY);
 if (currentScore != oldScore) {
  tft.setCursor(10, 450);
  tft.setTextColor(dimColor(HX8357_WHITE), dimColor(GROUND_COLOR));
  tft.setTextSize(2);
  tft.printf("Score: %d  Best: %d", currentScore, highScore);
  oldScore = currentScore;
}




if (birdY > 430 || birdY < 0 || (pipeX < 95 && pipeX + pipeWidth > 65 && (birdY - 10 < pipeGapY || birdY + 10 > pipeGapY + gapHeight))) {
  tft.fillScreen(dimColor(HX8357_RED));
  tft.setCursor(60, 220);
  tft.setTextColor(dimColor(HX8357_WHITE));
  tft.print("GAME OVER");
  delay(1000); drawMenu();
}
 if (digitalRead(BTN_SEL) == LOW) { animateAppClose(); delay(300); }
}
// Variable to store current brightness




uint16_t dimColor(uint16_t color) {
 // Keep brightness safely between 0.0 (pitch black) and 1.0 (full brightness)
 if (brightness < 0.0) brightness = 0.0;
 if (brightness > 1.0) brightness = 1.0;
  // Unpack the 16-bit color into Red, Green, and Blue
 uint8_t r = (color >> 11) & 0x1F;
 uint8_t g = (color >> 5) & 0x3F;
 uint8_t b = color & 0x1F;
  // Scale the colors down
 r = (uint8_t)(r * brightness);
 g = (uint8_t)(g * brightness);
 b = (uint8_t)(b * brightness);
  // Pack them back together and return the new dimmed color
 return (r << 11) | (g << 5) | b;
}


// --- BRIGHTNESS APP LOGIC ---
void setupBrightness() {
 tft.fillScreen(dimColor(HX8357_BLACK));
 tft.setTextColor(dimColor(HX8357_MAGENTA));
 tft.setTextSize(2);
 tft.setCursor(30, 50);
 tft.println("TAP FAST FOR BRIGHT");
 tft.setCursor(30, 80);
 tft.println("5 SECOND WINDOW");
 // Background slider area
 tft.drawRect(50, 200, 220, 40, dimColor(HX8357_WHITE));
 tapCount = 0;
 firstTap = false;
}
void runBrightnessApp() {
 unsigned long now = millis();
 // Check for taps
 if (ts.touched()) {


   if (!firstTap) {
     tapTimerStart = now;
     firstTap = true;
   }
   tapCount++;
 
   // Feedback: Fill the bar temporarily based on taps (max 25 taps for full bar)
   int barWidth = map(constrain(tapCount, 0, 25), 0, 25, 0, 216);
   tft.fillRect(52, 202, barWidth, 36, dimColor(HX8357_MAGENTA));
   delay(150); // Debounce
 }




 // Timer visualization
 if (firstTap) {
   long remaining = tapInterval - (now - tapTimerStart);
   if (remaining > 0) {
     tft.fillRect(50, 250, map(remaining, 0, tapInterval, 0, 220), 5, dimColor(HX8357_CYAN));
   } else {
     // 5 Seconds up! Calculate brightness
     // Max expected taps in 5s ~ 25 (5 per second)
     int newLevel = map(constrain(tapCount, 0, 25), 0, 25, 10, 255);
     brightness = (double)constrain(tapCount, 0, 25) / 25.0;


     // Reset for next round
     tft.fillRect(52, 202, 216, 36, dimColor(HX8357_BLACK));
     tft.fillRect(50, 250, 220, 5, dimColor(HX8357_BLACK));
     tapCount = 0;
     firstTap = false;
   
     tft.setCursor(50, 300); tft.setTextColor(dimColor(HX8357_BLACK)); tft.print("SET!"); // Erase old
     tft.setCursor(50, 300); tft.setTextColor(dimColor(HX8357_WHITE)); tft.printf("Level: %d", newLevel);
     delay(500);
     drawMenu();
   }
 }




 if (digitalRead(BTN_DWN) == LOW || digitalRead(BTN_SEL) == LOW) { drawMenu(); delay(300); }
}
//Brightness Update End


/* --- MAIN ARDUINO SETUP --- */
void setup() {
Serial.begin(115200);
pinMode(BTN_UP, INPUT_PULLUP);
pinMode(BTN_DWN, INPUT_PULLUP);
pinMode(BTN_SEL, INPUT_PULLUP);




ledcAttach(TFT_BL, PWM_FREQ, PWM_RES);




tft.begin();
tft.setRotation(0);
uint8_t mirrorVal = 0x48;
tft.sendCommand(0x36, &mirrorVal, 1);
ts.begin();
if (!lsm.begin_I2C()) Serial.println("IMU Error");




slots[0]=1; slots[1]=2; slots[2]=0; slots[3]=0; slots[4]=0; slots[5]=0;
runSlotEntry("SET SYSTEM TIME", "HH : MM : SS", true);
hr = (slots[0] * 10) + slots[1];
mn = (slots[2] * 10) + slots[3];
sc = (slots[4] * 10) + slots[5];




slots[0]=0; slots[1]=1; slots[2]=0; slots[3]=1; slots[4]=2; slots[5]=6;
runSlotEntry("SET SYSTEM DATE", "DD / MM / YY", false);
day = (slots[0] * 10) + slots[1];
month = (slots[2] * 10) + slots[3];
year = (slots[4] * 10) + slots[5];




isLocked = true;
drawLockScreen();
}




/* --- MAIN ARDUINO LOOP --- */
void loop() {
if (isLocked) {
 sensors_event_t accel, gyro, temp;
 lsm.getEvent(&accel, &gyro, &temp);




 float magnitude = sqrt(sq(accel.acceleration.x) + sq(accel.acceleration.y) + sq(accel.acceleration.z));




 if (shakeCount > 0 && millis() - lastShakeTime > shakeTimeout) {
   shakeCount = 0;
   drawLockScreen();
 }




 if (magnitude > shakeThreshold && (millis() - lastShakeTime > 250)) {
   shakeCount++;
   lastShakeTime = millis();
   updateProgressBar();




   if (shakeCount >= totalShakesNeeded) {
     isLocked = false;
     tft.fillScreen(HX8357_BLACK);
     tft.setTextColor(HX8357_GREEN);
     tft.setCursor(80, 220);
     tft.setTextSize(4);
     tft.println("UNLOCKED");
     delay(1500);
     drawMenu();
   }
 }
}
else {
 if (currentApp == MENU && digitalRead(BTN_SEL) == LOW) {
   isLocked = true;
   shakeCount = 0;
   drawLockScreen();
   delay(500);
 }
  if (currentApp == MENU) {
   if (ts.touched()) {
    
     TS_Point p = getCalibratedTouch();
   
     int currentX = p.x;
     int currentY = p.y;
   
     if (!isTouching) {
       lastTouchX = currentX;
       startTouchX = currentX;
       lastTouchY = currentY;
       isTouching = true;
     } else {
       int deltaX = currentX - lastTouchX;
       int deltaY = currentY - lastTouchY;
    
       if (abs(deltaX) > 10 && abs(deltaY) < 15) {
         scrollY += (int)(deltaX * speedMultiplier);
      
         if (scrollY < 0) scrollY += listHeight;
         if (scrollY >= listHeight) scrollY -= listHeight;
      
         drawMenu();
         lastTouchX = currentX;
         lastTouchY = currentY;
       } else if (abs(deltaY) >= 15) {
         lastTouchX = currentX;
         lastTouchY = currentY;
       }
     }
   } else {
     if (isTouching) {
      if (abs(lastTouchX - startTouchX) < 15) {
        for (int i = 0; i < totalItems; i++) {
          int itemPos = (i * itemHeight + scrollY) % listHeight;
          if (itemPos < 0) itemPos += listHeight;
          int displayY = itemPos - itemHeight;
        
          if (lastTouchY >= displayY + 10 && lastTouchY <= displayY + 120) {
            animateAppOpen(displayY + 10, menuColors[i]);
          
            if (i == 0) { currentApp = KEYBOARD; setupKeyboard(); }
            else if (i == 1) { currentApp = CLOCK; tft.fillScreen(HX8357_BLACK); }
            else if (i == 2) { currentApp = FLAPPY; setupFlappy(); }
            else if (i == 3) { currentApp = BRIGHTNESS; setupBrightness(); }
            else if (i == 4) { currentApp = APP5; setupApp5(); }
            else if (i == 5) { currentApp = APP6; setupApp6(); }
            else if (i == 6) { currentApp = APP7; setupApp7(); }
            break;
          }
        }
      }
       isTouching = false;
     }
   }
 }
 else if (currentApp == KEYBOARD) runKeyboard();
 else if (currentApp == CLOCK) runClock();
 else if (currentApp == FLAPPY) runFlappy();
 else if (currentApp == BRIGHTNESS) runBrightnessApp();
 else if (currentApp == APP5) runApp5();
 else if (currentApp == APP6) runApp6();
 else if (currentApp == APP7) runApp7();
}
}


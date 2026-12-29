#include "displayDriver.h"

#if defined ESP32_2432S028R || ESP32_2432S028_2USB

#include <TFT_eSPI.h>
#include <TFT_eTouch.h>
#include "media/images_320_170.h"
#include "media/images_bottom_320_70.h"
#include "media/myFonts.h"
#include "media/Free_Fonts.h"
#include "version.h"
#include "monitor.h"
#include "OpenFontRender.h"
#include <SPI.h>
#include "rotation.h"
#include "drivers/storage/nvMemory.h"
#include "drivers/storage/storage.h"
#include <WiFi.h>
#include "mining.h"

#define WIDTH 130 //320
#define HEIGHT 170 

extern nvMemory nvMem;

OpenFontRender render;
TFT_eSPI tft = TFT_eSPI();                  // Invoke library, pins defined in platformio.ini
TFT_eSprite background = TFT_eSprite(&tft); // Invoke library sprite
SPIClass hSPI(HSPI);
TFT_eTouch<TFT_eSPI> touch(tft, ETOUCH_CS, 0xFF, hSPI); 

extern monitor_data mMonitor;
extern pool_data pData;
extern DisplayDriver *currentDisplayDriver;
extern bool invertColors; 
extern TSettings Settings;
bool hasChangedScreen = true;

void getChipInfo(void){
  Serial.print("Chip: ");
  Serial.println(ESP.getChipModel());
  Serial.print("ChipRevision: ");
  Serial.println(ESP.getChipRevision());
  Serial.print("Psram size: ");
  Serial.print(ESP.getPsramSize() / 1024);
  Serial.println("KB");
  Serial.print("Flash size: ");
  Serial.print(ESP.getFlashChipSize() / 1024);
  Serial.println("KB");
  Serial.print("CPU frequency: ");
  Serial.print(ESP.getCpuFreqMHz());
  Serial.println("MHz");  
}

void esp32_2432S028R_Init(void)
{ 
  // getChipInfo();  
  tft.init();
  if (nvMem.loadConfig(&Settings))
    {      
     // Serial.print("Invert Colors: ");
     // Serial.println(Settings.invertColors);  
      invertColors = Settings.invertColors;           
    }  
#ifdef ESP32_2432S028_2USB
  // This panel needs colour inversion ON to show true colours; the
  // "invert colors" setting flips that default.
  tft.invertDisplay(!invertColors);
#else
  tft.invertDisplay(invertColors);
#endif
  tft.setRotation(1);    
  tft.setSwapBytes(true); // Swap the colour byte order when rendering
  if (invertColors) {
    tft.writecommand(ILI9341_GAMMASET);
    tft.writedata(2);
    delay(120);
    tft.writecommand(ILI9341_GAMMASET); //Gamma curve selected
    tft.writedata(1); 
  }
  hSPI.begin(TOUCH_CLK, TOUCH_MISO, TOUCH_MOSI, ETOUCH_CS);
  touch.init();

  TFT_eTouchBase::Calibation calibation = { 233, 3785, 3731, 120, 2 };
  touch.setCalibration(calibation);

  // Configuring screen backlight brightness using ledcontrol channel 0.
  // Using 5000Hz in 8bit resolution, which gives 0-255 possible duty cycle setting.
  ledcSetup(0, 5000, 8);
  ledcAttachPin(TFT_BL, 0);
  ledcWrite(0, Settings.Brightness);
 
  //background.createSprite(WIDTH, HEIGHT); // Background Sprite
  //background.setSwapBytes(true);
  //render.setDrawer(background);  // Link drawing object to background instance (so font will be rendered on background)
  //render.setLineSpaceRatio(0.9); // Espaciado entre texto

  // Load the font and check it can be read OK
  // if (render.loadFont(NotoSans_Bold, sizeof(NotoSans_Bold)))
  if (render.loadFont(DigitalNumbers, sizeof(DigitalNumbers)))
  {
    Serial.println("Initialise error");
    return;
  }
  
  pinMode(LED_PIN, OUTPUT);
  pinMode(LED_PIN_B, OUTPUT);
  pinMode(LED_PIN_G, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(LED_PIN_B, HIGH);
  digitalWrite(LED_PIN_G, HIGH);
  pData.bestDifficulty = "0";
  pData.workersHash = "0";
  pData.workersCount = 0;
  //Serial.println("=========== Fim Display ==============") ;
}

void esp32_2432S028R_AlternateScreenState(void)
{
  Serial.println("Switching display state");
  int screen_state_duty = ledcRead(0);
  // Switching the duty cycle for the ledc channel, where the TFT_BL pin is attached.
  if (screen_state_duty > 0) {
    ledcWrite(0, 0);
  } else {
    ledcWrite(0, Settings.Brightness);
  }
}

void esp32_2432S028R_AlternateRotation(void)
{
  tft.setRotation( flipRotation(tft.getRotation()) );
  hasChangedScreen = true;
}

bool bottomScreenBlue = true;

void printheap(){
  Serial.print("$$ Free Heap:");
  Serial.println(ESP.getFreeHeap()); 
  // Serial.printf("### stack WMark usage: %d\n", uxTaskGetStackHighWaterMark(NULL));
}

bool createBackgroundSprite(int16_t wdt, int16_t hgt){  // Set the background and link the render, used multiple times to fit in heap
  background.createSprite(wdt, hgt) ; //Background Sprite
  // printheap();
  if (background.created()) {
      background.setColorDepth(16);
      background.setSwapBytes(true);
      render.setDrawer(background); // Link drawing object to background instance (so font will be rendered on background)
      render.setLineSpaceRatio(0.9);      
  } else {
    Serial.println("#### Sprite Error ####");
    Serial.printf("Size w:%d h:%d \n", wdt, hgt);
    printheap();
  }
  return background.created();
}

extern unsigned long mPoolUpdate;

void printPoolData(){
  if ((hasChangedScreen) || (mPoolUpdate == 0) || (millis() - mPoolUpdate > UPDATE_POOL_min * 60 * 1000)){     
      if (Settings.PoolAddress != "tn.vkbit.com") { 
          pData = getPoolData();             
          background.createSprite(320,50); //Background Sprite
          if (!background.created()) {    
            Serial.println("###### POOL SPRITE ERROR ######");
          // Serial.printf("Pool data W:%d H:%s D:%s\n", pData.workersCount, pData.workersHash, pData.bestDifficulty);
            printheap();        
          }       
          background.setSwapBytes(true);
          if (bottomScreenBlue) {
            background.pushImage(0, -20, 320, 70, bottonPoolScreen);
            tft.pushImage(0,170,320,20,bottonPoolScreen);      
          } else {
            background.pushImage(0, -20, 320, 70, bottonPoolScreen_g);
            tft.pushImage(0,170,320,20,bottonPoolScreen_g);
          }
                
          render.setDrawer(background); // Link drawing object to background instance (so font will be rendered on background)
          render.setLineSpaceRatio(1);
          
          render.setFontSize(24);
          render.cdrawString(String(pData.workersCount).c_str(), 157, 16, TFT_BLACK);
          render.setFontSize(18);
          render.setAlignment(Align::BottomRight);
          render.cdrawString(pData.workersHash.c_str(), 265, 14, TFT_BLACK);
          render.setAlignment(Align::BottomLeft);
          render.cdrawString(pData.bestDifficulty.c_str(), 54, 14, TFT_BLACK);
          background.pushSprite(0,190);      
          background.deleteSprite();
      } else {
        pData.bestDifficulty = "TESTNET";
        pData.workersHash = "TESTNET";
        pData.workersCount = 1;
        tft.fillRect(0,170,320,70, TFT_DARKGREEN);        
        background.createSprite(320,40); //Background Sprite
        background.fillSprite(TFT_DARKGREEN);
          if (!background.created()) {    
            Serial.println("###### POOL SPRITE ERROR ######");
          // Serial.printf("Pool data W:%d H:%s D:%s\n", pData.workersCount, pData.workersHash, pData.bestDifficulty);
            printheap();        
          }
        background.setFreeFont(FF24);
        background.setTextDatum(TL_DATUM);
        background.setTextSize(1);
        background.setTextColor(TFT_WHITE, TFT_DARKGREEN);        
        background.drawString("TESTNET", 50, 0, GFXFF);
        background.pushSprite(0,185);  
        mPoolUpdate = millis();
        Serial.println("Testnet");
        background.deleteSprite();
      }
  }
}



// ---------------- Plain text main screen ----------------
// Black background, text drawn straight to the panel (no sprites, no images).
#define PT_BG     TFT_BLACK
#define PT_LABEL  0x9CD3
#define PT_VALUE  TFT_WHITE
#define PT_OK     TFT_GREEN
#define PT_BAD    0xFB2C
#define PT_BAR_H  22
#define PT_REFRESH_ms     1000   // full repaint period; state changes repaint at once
#define PT_LOG_ms        30000   // period of the serial summary line
#define PT_POOLRETRY_ms 120000   // retry period for the pool stats HTTPS call
// Section colours
#define PT_C_MINE 0x07FF   // cyan   - mining stats
#define PT_C_WIFI 0xFC9F   // pink   - WiFi
#define PT_C_POOL 0xFD20   // orange - pool
#define PT_C_STAT 0xFFE0   // yellow - pool stats
#define PT_C_HASH 0xFFE0   // yellow - hashrate
#define PT_C_DIM  0x7BEF   // grey

static void ptLabel(const char *txt, int x, int y, uint16_t color = PT_LABEL) {
  tft.setTextPadding(0);
  tft.setTextColor(color, PT_BG);
  tft.drawString(txt, x, y, 2);
}

// Value text; padW clears the leftovers of a previous longer value
static void ptValue(const String &txt, int x, int y, int padW, uint16_t color = PT_VALUE) {
  tft.setTextColor(color, PT_BG);
  tft.setTextPadding(padW);
  tft.drawString(txt, x, y, 2);
}

// Small drawn face (the built-in fonts have no smiley glyphs).
// mood: 0 = sad, 1 = neutral, 2 = happy
static void ptFace(TFT_eSPI &tft, int cx, int cy, int r, int mood, uint16_t color) {
  tft.fillCircle(cx, cy, r, color);
  tft.drawCircle(cx, cy, r, TFT_BLACK);
  int ex = r / 3 + 1;            // eye offset from centre
  int es = r >= 8 ? 2 : 1;       // eye width
  tft.fillRect(cx - ex - es + 1, cy - r / 3 - 1, es, es + 1, TFT_BLACK);
  tft.fillRect(cx + ex,          cy - r / 3 - 1, es, es + 1, TFT_BLACK);
  int m = r / 2 + 1;             // mouth half width
  int h = r / 4 + 1;             // mouth curve depth
  for (int dx = -m; dx <= m; dx++) {
    int curve = h * (m * m - dx * dx) / (m * m);
    int y = cy + r / 4;
    if (mood == 2) y += curve;          // corners up
    else if (mood == 0) y += h - curve; // corners down
    else y += h / 2;
    tft.drawPixel(cx + dx, y, TFT_BLACK);
    if (r >= 8) tft.drawPixel(cx + dx, y + 1, TFT_BLACK);
  }
}

// ---- Little miner animation, right of the hashrate ----
// A smiley swings a pickaxe at a gold block; sparkles fly on every hit.
// Drawn in a small sprite so it does not flicker.
#define PT_ANIM_X 236
#define PT_ANIM_Y 24
#define PT_ANIM_W 82
#define PT_ANIM_H 38
static bool ptAnimMining = false;

static void ptSparkle(TFT_eSPI &g, int x, int y, int r, uint16_t color) {
  g.drawFastHLine(x - r, y, 2 * r + 1, color);
  g.drawFastVLine(x, y - r, 2 * r + 1, color);
}

// Bear colours
#define PT_BEAR      0xC46A   // fur
#define PT_BEAR_DARK 0x8AA5   // ears
#define PT_BEAR_PALE 0xFF37   // muzzle, inner ear

// Bear head that can be drawn at any rotation (degrees clockwise).
// eyes: 0 = open, 1 = closed (blink / sleep), 2 = happy ^ ^, 3 = squeezed > <
static void ptBear(TFT_eSPI &g, int cx, int cy, int r, float deg, int eyes) {
  float a = deg * 0.0174533f;
  float co = cosf(a), si = sinf(a);
  // local (x right, y down) -> sprite coordinates
  #define BX(lx, ly) (cx + (int)lroundf((lx) * co - (ly) * si))
  #define BY(lx, ly) (cy + (int)lroundf((lx) * si + (ly) * co))
  int er = r * 4 / 10 + 1;
  float ex = r * 0.72f, ey = -r * 0.72f;
  g.fillCircle(BX(-ex, ey), BY(-ex, ey), er, PT_BEAR_DARK);
  g.fillCircle(BX( ex, ey), BY( ex, ey), er, PT_BEAR_DARK);
  g.fillCircle(BX(-ex, ey), BY(-ex, ey), er - 2, PT_BEAR_PALE);
  g.fillCircle(BX( ex, ey), BY( ex, ey), er - 2, PT_BEAR_PALE);
  g.fillCircle(cx, cy, r, PT_BEAR);
  // muzzle with nose
  float my = r * 0.38f;
  g.fillCircle(BX(0, my), BY(0, my), r * 45 / 100 + 1, PT_BEAR_PALE);
  g.fillCircle(BX(0, my - 1.5f), BY(0, my - 1.5f), 1, TFT_BLACK);
  g.drawLine(BX(0, my), BY(0, my), BX(0, my + 2.5f), BY(0, my + 2.5f), TFT_BLACK);
  // eyes
  float eyx = r * 0.42f, eyy = -r * 0.22f;
  for (int side = -1; side <= 1; side += 2) {
    float x = side * eyx;
    switch (eyes) {
      case 1: // closed
        g.drawLine(BX(x - 2, eyy), BY(x - 2, eyy), BX(x + 2, eyy), BY(x + 2, eyy), TFT_BLACK);
        break;
      case 2: // happy ^
        g.drawLine(BX(x - 2, eyy + 1), BY(x - 2, eyy + 1), BX(x, eyy - 1.5f), BY(x, eyy - 1.5f), TFT_BLACK);
        g.drawLine(BX(x + 2, eyy + 1), BY(x + 2, eyy + 1), BX(x, eyy - 1.5f), BY(x, eyy - 1.5f), TFT_BLACK);
        break;
      case 3: // squeezed > <
        g.drawLine(BX(x - side * 2, eyy - 2), BY(x - side * 2, eyy - 2), BX(x + side * 1.5f, eyy), BY(x + side * 1.5f, eyy), TFT_BLACK);
        g.drawLine(BX(x - side * 2, eyy + 2), BY(x - side * 2, eyy + 2), BX(x + side * 1.5f, eyy), BY(x + side * 1.5f, eyy), TFT_BLACK);
        break;
      default: // open
        g.fillCircle(BX(x, eyy), BY(x, eyy), 1, TFT_BLACK);
        break;
    }
  }
  #undef BX
  #undef BY
}

static void ptGoldBlock(TFT_eSPI &g, int bx) {
  g.fillRoundRect(bx, 13, 22, 22, 5, 0xFD20);
  g.drawRoundRect(bx, 13, 22, 22, 5, 0xFFE0);
  g.setTextDatum(TL_DATUM);
  g.setTextPadding(0);
  g.setTextColor(TFT_BLACK);
  // Bitcoin sign: a bold B with two short strokes sticking out above and below
  g.drawString("B", bx + 7, 16, 2);
  g.drawString("B", bx + 8, 16, 2);
  for (int x = bx + 10; x <= bx + 13; x += 3) {
    g.drawFastVLine(x, 16, 3, TFT_BLACK);
    g.drawFastVLine(x, 30, 3, TFT_BLACK);
  }
}

static void ptHitSparkles(TFT_eSPI &g, int stage) {
  if (stage == 0) {
    ptSparkle(g, 52, 8, 2, 0xFFE0);
    ptSparkle(g, 62, 5, 1, 0xFC9F);
    ptSparkle(g, 44, 11, 1, 0x07FF);
  } else if (stage == 1) {
    ptSparkle(g, 50, 4, 3, 0xFFE0);
    ptSparkle(g, 66, 3, 2, 0xFC9F);
    ptSparkle(g, 40, 6, 2, 0x07FF);
    ptSparkle(g, 78, 7, 1, TFT_WHITE);
  } else {
    g.drawPixel(48, 1, 0xFFE0);
    g.drawPixel(70, 1, 0xFC9F);
    g.drawPixel(36, 3, 0x07FF);
  }
}

// 40 frame loop at ~5 fps:
//   0..23  the bear swings a pickaxe at the gold block (3 swings), blinking now and then
//   24..31 it rolls over to the block and bumps it
//   32..39 it rolls back home
static void ptDrawAnim() {
  static TFT_eSprite spr(&tft);
  static bool made = false;
  static uint8_t f = 0;
  if (!made) {
    spr.setColorDepth(16);
    made = (spr.createSprite(PT_ANIM_W, PT_ANIM_H) != nullptr);
    if (!made) return;
  }
  spr.fillSprite(PT_BG);
  const int homeX = 15, bearY = 25, bearR = 10, blockX = 58;

  if (!ptAnimMining) {
    // Nothing to mine: the bear takes a nap
    ptBear(spr, homeX, bearY, bearR, 0, 1);
    spr.setTextDatum(TL_DATUM);
    spr.setTextPadding(0);
    spr.setTextColor(PT_C_DIM, PT_BG);
    spr.drawString((f / 3) % 2 ? "z Z z" : "  z Z", 32, 2, 2);
    f++;
    spr.pushSprite(PT_ANIM_X, PT_ANIM_Y);
    return;
  }

  uint8_t fr = f % 40;
  f = (f + 1) % 40;

  if (fr < 24) {
    // ---- Mining with the pickaxe ----
    static const int8_t swing[8] = { -35, -35, 0, 45, 82, 82, 45, 0 };
    uint8_t sw = fr % 8;
    ptGoldBlock(spr, blockX + (sw == 4 ? 2 : 0));
    const int px = 25, py = 26, len = 22;
    float a = swing[sw] * 0.0174533f;
    float sx = sinf(a), cx = cosf(a);
    int tx = px + (int)(len * sx), ty = py - (int)(len * cx);
    spr.drawLine(px, py, tx, ty, 0xA2A5);
    spr.drawLine(px + 1, py, tx + 1, ty, 0xA2A5);
    int hx = (int)(6 * cx), hy = (int)(6 * sx);
    for (int o = -1; o <= 1; o++)
      spr.drawLine(tx - hx + o, ty - hy, tx + hx + o, ty + hy, 0xDEFB);
    // squeeze the eyes on impact, blink once per loop, otherwise look happy
    int eyes = (sw == 4 || sw == 5) ? 3 : (fr == 9 ? 1 : 2);
    ptBear(spr, homeX, bearY, bearR, 0, eyes);
    if (sw == 4) ptHitSparkles(spr, 0);
    else if (sw == 5) ptHitSparkles(spr, 1);
    else if (sw == 6) ptHitSparkles(spr, 2);
  } else {
    // ---- Rolling to the block and back ----
    uint8_t r = fr - 24;                    // 0..15
    uint8_t step = r < 8 ? r : 15 - r;      // 0..7..0
    int travel = blockX - bearR - 2 - homeX; // stops just short of the block
    int x = homeX + travel * step / 7;
    float deg = 360.0f * step / 7;
    bool bump = (r == 7 || r == 8);
    ptGoldBlock(spr, blockX + (bump ? 2 : 0));
    ptBear(spr, x, bearY, bearR, deg, bump ? 3 : (step == 0 ? 2 : 0));
    if (r == 7) ptHitSparkles(spr, 0);
    else if (r == 8) ptHitSparkles(spr, 1);
    else if (r == 9) ptHitSparkles(spr, 2);
  }
  spr.pushSprite(PT_ANIM_X, PT_ANIM_Y);
}

void esp32_2432S028R_MinerScreen(unsigned long mElapsed)
{
  mining_data data = getMiningData(mElapsed);

  // Pool statistics come from an HTTPS call (a TLS handshake costs seconds of CPU).
  // getPoolData() caches a good answer for UPDATE_POOL_min; failures are retried slowly.
  static unsigned long lastPoolTry = 0;
  static String poolStats = "n/a";
  static int lastPoolIdx = -1;
  int poolIdx = getActivePoolIndex();
  if (poolIdx != lastPoolIdx) { lastPoolTry = 0; poolStats = "n/a"; } // failover: ask the new pool
  if (lastPoolTry == 0 || millis() - lastPoolTry > PT_POOLRETRY_ms) {
    pData = getPoolData();
    lastPoolTry = millis() | 1;
    if (pData.bestDifficulty != "P")
      poolStats = "workers " + String(pData.workersCount) + "   " + pData.workersHash + "   best " + pData.bestDifficulty;
  }

  // ---- System state ----
  bool wifiOk = (WiFi.status() == WL_CONNECTED);
  bool poolOk = wifiOk && isPoolConnected();
  int state;
  const char *stateTxt;
  uint16_t stateBg, stateFg;
  if (!wifiOk) {
    state = 0; stateTxt = "NO WIFI"; stateBg = TFT_RED;       stateFg = TFT_WHITE;
  } else if (!poolOk && poolSwitchedRecently(15000)) {
    state = 1; stateTxt = "POOL SWITCH"; stateBg = TFT_ORANGE;    stateFg = TFT_BLACK;
  } else if (!poolOk) {
    state = 2; stateTxt = "POOL CONNECT"; stateBg = TFT_ORANGE;    stateFg = TFT_BLACK;
  } else if (!isPoolSubscribed() || data.currentHashRate.toFloat() <= 0) {
    state = 3; stateTxt = "WAITING JOB"; stateBg = TFT_YELLOW;    stateFg = TFT_BLACK;
  } else {
    state = 4; stateTxt = "MINING"; stateBg = TFT_DARKGREEN; stateFg = TFT_WHITE;
  }

  static int lastState = -1;
  static unsigned long lastPaint = 0;

  // Painting takes CPU away from hashing: only do it every PT_REFRESH_ms,
  // or straight away when the state, the pool or the screen changed.
  bool paint = hasChangedScreen || state != lastState || poolIdx != lastPoolIdx ||
               lastPaint == 0 || millis() - lastPaint >= PT_REFRESH_ms;
  lastPoolIdx = poolIdx;
  if (!paint) return;
  lastPaint = millis() | 1;

  tft.setTextDatum(TL_DATUM);

  if (hasChangedScreen) {
    // Static part: background, labels, separator
    tft.fillScreen(PT_BG);
    ptLabel("Shares",    4,  66, PT_C_MINE);  ptLabel("Valid blocks", 166, 66, PT_C_MINE);
    ptLabel("Best diff", 4,  83, PT_C_MINE);  ptLabel("Templates",    166, 83, PT_C_MINE);
    ptLabel("Total",     4, 100, PT_C_MINE);
    ptLabel("Uptime",    4, 117, PT_C_MINE);
    for (int x = 0; x < 320; x += 8) tft.drawFastHLine(x, 137, 4, PT_C_DIM); // dashed separator
    ptLabel("WiFi",      4, 141, PT_C_WIFI);
    ptLabel("Pool",      4, 175, PT_C_POOL);
    ptLabel("Stats",     4, 209, PT_C_STAT);
    lastState = -1;
  }
  hasChangedScreen = false;

  // ---- Status bar: state, temperature, clock ----
  if (state != lastState) {
    tft.fillRect(0, 0, 320, PT_BAR_H, stateBg);
    tft.setFreeFont(FSSB9);
    tft.setTextPadding(0);
    tft.setTextColor(stateFg, stateBg);
    tft.drawString(stateTxt, 30, 3, GFXFF);
    // Happy when mining, neutral while waiting for work, sad otherwise
    ptFace(tft, 14, 10, 8, state == 4 ? 2 : (state == 3 ? 1 : 0), 0xFFE0);
    tft.setTextFont(2);
    lastState = state;
  }
  tft.setTextDatum(TR_DATUM);
  tft.setTextColor(stateFg, stateBg);
  tft.setTextPadding(84);
  tft.drawString(data.temp + " C  " + data.currentTime, 314, 3, 2);
  tft.setTextDatum(TL_DATUM);

  // ---- Hashrate ----
  tft.setFreeFont(FSSB18);
  tft.setTextColor(state == 4 ? PT_C_HASH : PT_C_DIM, PT_BG);
  tft.setTextPadding(228);
  tft.drawString(">> " + data.currentHashRate + " KH/s", 6, 29, GFXFF);
  tft.setTextFont(2);
  ptAnimMining = (state == 4); // the animation itself runs from AnimateCurrentScreen

  // ---- Mining stats ----
  ptValue(data.completedShares, 78,  66, 84);
  if (data.valids.toInt() > 0) ptValue(data.valids + " \\o/", 256, 66, 60, PT_C_HASH); // a block!
  else                         ptValue(data.valids, 256, 66, 60);
  ptValue(data.bestDiff,        78,  83, 84);
  ptValue(data.templates,       256, 83, 60);
  ptValue(data.totalMHashes + " MH", 78, 100, 200);
  String upTxt = data.timeMining;          // "<days>  HH:MM:SS"
  upTxt.replace("  ", "d ");
  ptValue(upTxt + "  <3", 78, 117, 200);

  // ---- WiFi ----
  String ssid = WiFi.SSID();
  if (ssid.length() > 20) ssid = ssid.substring(0, 20);
  ptValue(ssid.length() ? ssid : String("-"), 52, 141, 146);
  if (wifiOk) {
    // Signal bars from RSSI
    int rssi = WiFi.RSSI();
    const char *bars = rssi >= -60 ? "[||||]" : rssi >= -70 ? "[|||.]" : rssi >= -80 ? "[||..]" : "[|...]";
    uint16_t barColor = rssi >= -70 ? PT_OK : rssi >= -80 ? PT_C_POOL : PT_BAD;
    ptValue(String(bars) + " " + String(rssi) + "dBm", 200, 141, 116, barColor);
  } else {
    ptValue("[x] offline", 200, 141, 116, PT_BAD);
  }
  ptValue(wifiOk ? WiFi.localIP().toString() : String("-"), 52, 158, 146);
  ptFace(tft, 41, 149, 6, wifiOk ? 2 : 0, wifiOk ? PT_OK : PT_BAD);

  // ---- Pool ----
  ptValue(getActivePoolAddress() + ":" + String(getActivePoolPort()), 52, 175, 264);
  ptValue(poolIdx == 0 ? String("MAIN") : "BACKUP " + String(poolIdx), 52, 192, 84, poolIdx == 0 ? PT_OK : PT_C_STAT);
  if (poolOk) ptValue("<-> connected", 140, 192, 150, PT_OK);
  else        ptValue("-x- disconnected", 140, 192, 150, PT_BAD);
  ptValue(poolStats, 52, 209, 264, 0xDEFB);
  ptFace(tft, 41, 183, 6, poolOk ? 2 : 0, poolOk ? PT_OK : PT_BAD);

  tft.setTextPadding(0);

  static unsigned long lastLog = 0;
  if (lastLog == 0 || millis() - lastLog >= PT_LOG_ms) {
    lastLog = millis() | 1;
    Serial.printf(">>> [%lu ms] Completed %s share(s), %s Khashes, avg. hashrate %s KH/s\n", millis(),
                  data.completedShares.c_str(), data.totalKHashes.c_str(), data.currentHashRate.c_str());
  }

  #ifdef DEBUG_MEMORY
    // Print heap
    printheap();
  #endif
}

void esp32_2432S028R_ClockScreen(unsigned long mElapsed)
{

  if (hasChangedScreen) tft.pushImage(0, 0, minerClockWidth, minerClockHeight, minerClockScreen);
  
  printPoolData();

  hasChangedScreen = false;

  clock_data data = getClockData(mElapsed);

 // Create background sprite to print data at once
  createBackgroundSprite(270,36);

  // Print background screen
  background.pushImage(0, -130, minerClockWidth, minerClockHeight, minerClockScreen);
  // Hashrate
  render.setFontSize(25);
  render.setFontColor(TFT_BLACK);
  render.rdrawString(data.currentHashRate.c_str(), 95, 0, TFT_BLACK);

  // Print BlockHeight
  render.setFontSize(18);
  render.rdrawString(data.blockHeight.c_str(), 254, 9, TFT_BLACK);

  // Push prepared background to screen
  background.pushSprite(0, 130);
  // Delete sprite to free the memory heap
  background.deleteSprite(); 

  createBackgroundSprite(169,105);
  // Print background screen
  background.pushImage(-130, -3, minerClockWidth, minerClockHeight, minerClockScreen);
  
  // Print BTC Price
  background.setFreeFont(FSSB9);
  background.setTextSize(1);
  background.setTextDatum(TL_DATUM);
  background.setTextColor(TFT_BLACK);
  background.drawString(data.btcPrice.c_str(), 202-130, 0, GFXFF);
 
  // Print Hour
  background.setFreeFont(FF23);
  background.setTextSize(2);
  background.setTextColor(0xDEDB, TFT_BLACK);
  background.drawString(data.currentTime.c_str(), 0, 50, GFXFF);
 
  // Push prepared background to screen
  background.pushSprite(130, 3);

  // Delete sprite to free the memory heap
  background.deleteSprite();   

  Serial.printf(">>> Completed %s share(s), %s Khashes, avg. hashrate %s KH/s\n",
                data.completedShares.c_str(), data.totalKHashes.c_str(), data.currentHashRate.c_str());

  #ifdef DEBUG_MEMORY
  // Print heap
  printheap();
  #endif
}

void esp32_2432S028R_GlobalHashScreen(unsigned long mElapsed)
{
  if (hasChangedScreen) tft.pushImage(0, 0, globalHashWidth, globalHashHeight, globalHashScreen);
  
  printPoolData();
  
  hasChangedScreen = false;
  
  coin_data data = getCoinData(mElapsed);

  // Create background sprite to print data at once
  createBackgroundSprite(169,105);
  // Print background screen
  background.pushImage(-160, -3, minerClockWidth, minerClockHeight, globalHashScreen);
  
  // Print BTC Price
  background.setFreeFont(FSSB9);
  background.setTextSize(1);
  background.setTextDatum(TL_DATUM);
  background.setTextColor(TFT_BLACK);
  background.drawString(data.btcPrice.c_str(), 198-160, 0, GFXFF);
  // Print Hour
  background.setFreeFont(FSSB9);
  background.setTextSize(1);
  background.setTextDatum(TL_DATUM);
  background.setTextColor(TFT_BLACK);
  background.drawString(data.currentTime.c_str(), 268-160, 0, GFXFF);

  // Print Last Pool Block
  background.setFreeFont(FSS9);
  background.setTextDatum(TR_DATUM);
  background.setTextColor(0x9C92);
  background.drawString(data.halfHourFee.c_str(), 302-160, 49, GFXFF);

  // Print Difficulty
  background.setFreeFont(FSS9);
  background.setTextDatum(TR_DATUM);
  background.setTextColor(0x9C92);
  background.drawString(data.netwrokDifficulty.c_str(), 302-160, 85, GFXFF);
  // Push prepared background to screen
  background.pushSprite(160, 3);
  // Delete sprite to free the memory heap
  background.deleteSprite();   

 // Create background sprite to print data at once
  createBackgroundSprite(280,30);
  // Print background screen
  background.pushImage(0, -139, minerClockWidth, minerClockHeight, globalHashScreen);
  //background.fillSprite(TFT_CYAN);
  // Print Global Hashrate
  render.setFontSize(17);
  render.rdrawString(data.globalHashRate.c_str(), 274, 145-139, TFT_BLACK);

  // Draw percentage rectangle
  int x2 = 2 + (138 * data.progressPercent / 100);
  background.fillRect(2, 149-139, x2, 168, 0xDEDB);

  // Print Remaining BLocks
  background.setTextFont(FONT2);
  background.setTextSize(1); 
  background.setTextDatum(MC_DATUM);
  background.setTextColor(TFT_BLACK);
  background.drawString(data.remainingBlocks.c_str(), 72, 159-139, FONT2);

  // Push prepared background to screen
  background.pushSprite(0, 139);
  // Delete sprite to free the memory heap
  background.deleteSprite();   

 // Create background sprite to print data at once
  createBackgroundSprite(140,40);
  // Print background screen
  background.pushImage(-5, -100, minerClockWidth, minerClockHeight, globalHashScreen);
  //background.fillSprite(TFT_CYAN);
  // Print BlockHeight
  render.setFontSize(28);
  render.rdrawString(data.blockHeight.c_str(), 140-5, 104-100, 0xDEDB);

  // Push prepared background to screen
  background.pushSprite(5, 100);
  // Delete sprite to free the memory heap
  background.deleteSprite();   

  Serial.printf(">>> Completed %s share(s), %s Khashes, avg. hashrate %s KH/s\n",
                data.completedShares.c_str(), data.totalKHashes.c_str(), data.currentHashRate.c_str());

  #ifdef DEBUG_MEMORY
  // Print heap
  printheap();
  #endif
}
void esp32_2432S028R_BTCprice(unsigned long mElapsed)
{
  
  if (hasChangedScreen) tft.pushImage(0, 0, priceScreenWidth, priceScreenHeight, priceScreen);
  printPoolData();
  hasChangedScreen = false;

  clock_data data = getClockData(mElapsed);

 // Create background sprite to print data at once
  createBackgroundSprite(270,36);

  // Print background screen
  background.pushImage(0, -130, priceScreenWidth, priceScreenHeight, priceScreen);
  // Hashrate
  render.setFontSize(25);
  render.setFontColor(TFT_BLACK);
  render.rdrawString(data.currentHashRate.c_str(), 95, 0, TFT_BLACK);

  // Print BlockHeight
  render.setFontSize(18);
  render.rdrawString(data.blockHeight.c_str(), 254, 9, TFT_WHITE);

  // Push prepared background to screen
  background.pushSprite(0, 130);
  // Delete sprite to free the memory heap
  background.deleteSprite(); 

  createBackgroundSprite(180,105);
  // Print background screen
  background.pushImage(-130, -3, priceScreenWidth, priceScreenHeight, priceScreen);
  
  // Print Hour
  background.setFreeFont(FSSB9);
  background.setTextSize(1);
  background.setTextDatum(TL_DATUM);
  background.setTextColor(TFT_BLACK);
  background.drawString(data.currentTime.c_str(), 202-130, 0, GFXFF);
 
  // Print BTC Price
  background.setFreeFont(FF24);
  background.setTextDatum(TL_DATUM);
  background.setTextSize(1);
  background.setTextColor(0xDEDB, TFT_BLACK);
  background.drawString(data.btcPrice.c_str(), 0, 50, GFXFF);
 
  // Push prepared background to screen
  background.pushSprite(130, 3);

  // Delete sprite to free the memory heap
  background.deleteSprite();   

  Serial.printf(">>> Completed %s share(s), %s Khashes, avg. hashrate %s KH/s\n",
                data.completedShares.c_str(), data.totalKHashes.c_str(), data.currentHashRate.c_str());

  #ifdef DEBUG_MEMORY
  // Print heap
  printheap();
  #endif
}

void esp32_2432S028R_LoadingScreen(void)
{
  tft.fillScreen(TFT_BLACK);
  tft.pushImage(0, 33, initWidth, initHeight, initScreen);
  tft.setTextColor(TFT_BLACK);
  tft.drawString(CURRENT_VERSION, 24, 147, FONT2);
  // delay(2000);
  // tft.fillScreen(TFT_BLACK);
  // tft.pushImage(0, 0, initWidth, initHeight, MinerScreen);
}

void esp32_2432S028R_SetupScreen(void)
{
  tft.fillScreen(TFT_BLACK);
  tft.pushImage(0, 33, setupModeWidth, setupModeHeight, setupModeScreen);
}

void esp32_2432S028R_AnimateCurrentScreen(unsigned long frame)
{
  // Called every ~100 ms: animate the main screen at ~5 frames per second
  if (currentDisplayDriver->current_cyclic_screen != 0 || hasChangedScreen) return;
  if (frame % 2) return;
  ptDrawAnim();
}

// Variables para controlar el parpadeo con millis()
unsigned long previousMillis = 0;
unsigned long previousTouchMillis = 0;
char currentScreen = 0;

void esp32_2432S028R_DoLedStuff(unsigned long frame)
{
  unsigned long currentMillis = millis();    
#ifdef CYD_TOUCH_NAV
  // / Check the touch coordinates 110x185 210x240
  if (currentMillis - previousTouchMillis >= 500)
    { 
      int16_t t_x , t_y;  // To store the touch coordinates
      bool pressed = touch.getXY(t_x, t_y);
      if (pressed) {                        
          if (((t_x > 109)&&(t_x < 211)) && ((t_y > 185)&&(t_y < 241))) {
            bottomScreenBlue ^= true;
            hasChangedScreen = true;
          } else if((t_x > 235) && ((t_y > 0)&&(t_y < 16))) {
            // Touching the top right corner of the screen, roughly in the gray status label.
            // Disabling the screen backlight. 
            esp32_2432S028R_AlternateScreenState();
          }
          else
            if (t_x > 160) {
              // next screen
             // Serial.printf("Next screen touch( x:%d y:%d )\n", t_x, t_y);              
              currentDisplayDriver->current_cyclic_screen = (currentDisplayDriver->current_cyclic_screen + 1) % currentDisplayDriver->num_cyclic_screens;
            } else if (t_x < 160)
            {
              // Previus screen
             // Serial.printf("Previus screen touch( x:%d y:%d )\n", t_x, t_y);              
              /* Serial.println(currentDisplayDriver->current_cyclic_screen); */
              currentDisplayDriver->current_cyclic_screen = currentDisplayDriver->current_cyclic_screen - 1;      
              if (currentDisplayDriver->current_cyclic_screen<0) currentDisplayDriver->current_cyclic_screen = currentDisplayDriver->num_cyclic_screens - 1;              
            }
      }
      previousTouchMillis = currentMillis;
    }
#endif // CYD_TOUCH_NAV

    if (currentScreen != currentDisplayDriver->current_cyclic_screen) hasChangedScreen ^= true;
    currentScreen = currentDisplayDriver->current_cyclic_screen;

  switch (mMonitor.NerdStatus)
  {
  case NM_waitingConfig:
    digitalWrite(LED_PIN, LOW); // LED encendido de forma continua
    break;

  case NM_Connecting:
    if (currentMillis - previousMillis >= 500)
    { // 0.5sec blink
      previousMillis = currentMillis;
      // Serial.print("C");
      digitalWrite(LED_PIN, HIGH);
      digitalWrite(LED_PIN_B, !digitalRead(LED_PIN)); // Cambia el estado del LED
    }
    break;

  case NM_hashing:
    if (currentMillis - previousMillis >= 500)
    { // 0.1sec blink
      // Serial.print("h");
      previousMillis = currentMillis;
      digitalWrite(LED_PIN_B, HIGH);
      digitalWrite(LED_PIN, !digitalRead(LED_PIN)); // Cambia el estado del LED      
    }
    break;
  }
  

}

CyclicScreenFunction esp32_2432S028RCyclicScreens[] = {esp32_2432S028R_MinerScreen, esp32_2432S028R_ClockScreen, esp32_2432S028R_GlobalHashScreen, esp32_2432S028R_BTCprice};

DisplayDriver esp32_2432S028RDriver = {
    esp32_2432S028R_Init,
    esp32_2432S028R_AlternateScreenState,
    esp32_2432S028R_AlternateRotation,
    esp32_2432S028R_LoadingScreen,
    esp32_2432S028R_SetupScreen,
    esp32_2432S028RCyclicScreens,
    esp32_2432S028R_AnimateCurrentScreen,
    esp32_2432S028R_DoLedStuff,
    SCREENS_ARRAY_SIZE(esp32_2432S028RCyclicScreens),
    0,
    WIDTH,
    HEIGHT};
#endif

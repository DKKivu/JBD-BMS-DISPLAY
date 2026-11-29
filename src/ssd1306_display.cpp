#include "ssd1306_display.h"
#include "config.h"
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <cstring>
#include <cmath>

namespace bms {

namespace {
Adafruit_SSD1306 g_display(config::kScreenWidth, config::kScreenHeight,
                           &Wire, config::kOledReset);

void centeredPrint(const char* txt, int y) {
    int16_t x1, y1; uint16_t w, h;
    g_display.getTextBounds(txt, 0, 0, &x1, &y1, &w, &h);
    g_display.setCursor((config::kScreenWidth - w) / 2, y);
    g_display.print(txt);
}
}  // namespace

void SSD1306Display::begin() {
    Wire.begin(config::kOledSda, config::kOledScl);
    Wire.setClock(400000);
    if (!g_display.begin(SSD1306_SWITCHCAPVCC, config::kOledAddr)) {
        Serial.println("[OLED] Init failed");
        while (true) delay(1000);
    }
    g_display.clearDisplay();
    g_display.display();
    showMessage("JBD MONITOR", "ESP32-C3", "I2C OLED");
}

void SSD1306Display::showMessage(const char* l1, const char* l2, const char* l3) {
    g_display.clearDisplay();
    g_display.setTextColor(SSD1306_WHITE);
    g_display.setTextSize(1);
    const char* lines[] = { l1, l2, l3 };
    for (int i = 0; i < 3; i++) {
        if (strlen(lines[i]) == 0) continue;
        centeredPrint(lines[i], 12 + i * 16);
    }
    g_display.display();
}

void SSD1306Display::showDashboard(const Data& d) {
    if (!d.valid) return;

    g_display.clearDisplay();
    g_display.setTextColor(SSD1306_WHITE);
    g_display.setTextSize(1);

    constexpr int CX1 = 42, CX2 = 85;
    constexpr int RY1 = 16, RY2 = 32, RY3 = 48;

    g_display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
    g_display.drawLine(CX1, 0, CX1, 63, SSD1306_WHITE);
    g_display.drawLine(CX2, 0, CX2, 63, SSD1306_WHITE);
    g_display.drawLine(0, RY1, 127, RY1, SSD1306_WHITE);
    g_display.drawLine(0, RY2, 127, RY2, SSD1306_WHITE);
    g_display.drawLine(0, RY3, 127, RY3, SSD1306_WHITE);

    auto cellX = [](int col) { return col == 0 ? 0 : col == 1 ? CX1 : CX2; };
    auto cellW = [](int col) { return col == 0 ? CX1 : col == 1 ? (CX2 - CX1) : (128 - CX2); };
    auto cellY = [](int row) { return row == 0 ? 0 : row == 1 ? RY1 : row == 2 ? RY2 : RY3; };
    auto drawCell = [&](int col, int row, const char* txt) {
        int w  = (int)strlen(txt) * 6;
        int px = cellX(col) + (cellW(col) - w) / 2;
        g_display.setCursor(px, cellY(row) + 4);
        g_display.print(txt);
    };

    char buf[16];

    const char* mode = "IDLE";
    if      (d.current >  0.05f) mode = "CHRG";
    else if (d.current < -0.05f) mode = "DCHG";
    drawCell(0, 0, mode);
    snprintf(buf, sizeof(buf), "%u%%", d.soc);      drawCell(1, 0, buf);
    snprintf(buf, sizeof(buf), "%.1fV", d.voltage); drawCell(2, 0, buf);

    snprintf(buf, sizeof(buf), "%+.1fA", d.current);    drawCell(0, 1, buf);
    snprintf(buf, sizeof(buf), "%dW", (int)d.power);    drawCell(1, 1, buf);
    snprintf(buf, sizeof(buf), "%.1fC", d.temperature); drawCell(2, 1, buf);

    snprintf(buf, sizeof(buf), "%.1fAh", d.remainingAh); drawCell(0, 2, buf);
    snprintf(buf, sizeof(buf), "%.0fAh", d.nominalAh);   drawCell(1, 2, buf);
    snprintf(buf, sizeof(buf), "cy%u", d.cycles);        drawCell(2, 2, buf);

    snprintf(buf, sizeof(buf), "%uS", d.cellCount);   drawCell(0, 3, buf);
    snprintf(buf, sizeof(buf), "%uNTC", d.ntcCount);  drawCell(1, 3, buf);

    constexpr int dvdW = 18, dvdH = 8;
    constexpr int dvdMinX = CX2 + 2;
    constexpr int dvdMaxX = 128 - 2 - dvdW;
    constexpr int dvdMinY = RY3 + 1;
    constexpr int dvdMaxY = 64 - 1 - dvdH;

    if (fabsf(dvdVX_) < 0.1f) dvdVX_ = 2.0f;
    if (fabsf(dvdVY_) < 0.1f) dvdVY_ = 0.8f;

    dvdX_ += dvdVX_;
    dvdY_ += dvdVY_;
    if (dvdX_ <= dvdMinX) { dvdX_ = dvdMinX; dvdVX_ =  fabsf(dvdVX_); }
    if (dvdX_ >= dvdMaxX) { dvdX_ = dvdMaxX; dvdVX_ = -fabsf(dvdVX_); }
    if (dvdY_ <= dvdMinY) { dvdY_ = dvdMinY; dvdVY_ =  fabsf(dvdVY_); }
    if (dvdY_ >= dvdMaxY) { dvdY_ = dvdMaxY; dvdVY_ = -fabsf(dvdVY_); }

    g_display.setCursor((int)dvdX_, (int)dvdY_);
    g_display.print("DVD");

    g_display.display();
}

void SSD1306Display::showCandidateList(const CandidateView* items,
                                       int count, int selectedIdx) {
    if (count == 0) { showMessage("NO CANDIDATES", "PRESS TO RETRY"); return; }

    if (selectedIdx < 0)      selectedIdx = 0;
    if (selectedIdx >= count) selectedIdx = count - 1;

    g_display.clearDisplay();
    g_display.setTextColor(SSD1306_WHITE);
    g_display.setTextSize(1);

    char hdr[24];
    snprintf(hdr, sizeof(hdr), "SEL %d/%d %d",
             selectedIdx + 1, count, items[selectedIdx].rssi);
    centeredPrint(hdr, 0);

    constexpr int VISIBLE = 5;
    int offset = 0;
    if (count > VISIBLE) {
        offset = selectedIdx - VISIBLE / 2;
        if (offset < 0) offset = 0;
        if (offset > count - VISIBLE) offset = count - VISIBLE;
    }
    for (int i = 0; i < VISIBLE && offset + i < count; i++) {
        int idx = offset + i;
        char cur  = (idx == selectedIdx) ? '>' : ' ';
        char mark = items[idx].isLastConnected ? '*'
                  : items[idx].isDefault       ? '+'
                                               : ' ';
        char line[24];
        snprintf(line, sizeof(line), "%c%c%s", cur, mark, items[idx].mac);
        g_display.setCursor(0, 10 + i * 10);
        g_display.print(line);
    }
    g_display.display();
}

}  // namespace bms
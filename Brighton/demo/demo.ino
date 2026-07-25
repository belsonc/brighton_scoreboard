#include <Arduino.h>
#include "epd_driver.h"
#include "firasans.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "Button2.h"
#include "utilities.h"

// ✅ LOGOS
#include "logos/brighton.h"
#include "logos/burnley.h"
#include "logos/arsenal.h"
#include "logos/aston_villa.h"
#include "logos/bournemouth.h"
#include "logos/brentford.h"
#include "logos/chelsea.h"
#include "logos/crystal_palace.h"
#include "logos/everton.h"
#include "logos/fulham.h"
#include "logos/leeds.h"
#include "logos/liverpool.h"
#include "logos/luton.h"
#include "logos/man_city.h"
#include "logos/man_utd.h"
#include "logos/newcastle.h"
#include "logos/nottingham_forest.h"
#include "logos/sheffield_utd.h"
#include "logos/tottenham.h"
#include "logos/west_ham.h"
#include "logos/wolves.h"

// ===== WIFI =====
#define WIFI_SSID "Fios-47M4N"
#define WIFI_PASSWORD "gear707cans8412cry"

// ===== API =====
#define API_KEY "2e971963e13c442aa7a60299097be591"

// ===== GLOBALS =====


  // ===== HARDWARE =====

uint8_t *framebuffer;

Button2 btnMatch(BUTTON_1);
Button2 btnTable(BUTTON_2);

  // ===== API CACHE =====

String cachedMatch = "";
String liveScoreLine = "";
String liveMinuteLine = "";
bool matchLive = false;

String tablePos[5];
String tableTeam[5];
String tablePts[5];

  // ===== REFRESH TIMING =====

unsigned long lastStandingsFetch = 0;
unsigned long lastMatchFetch = 0;

const unsigned long STANDINGS_REFRESH =
    15UL * 60UL * 1000UL;

const unsigned long MATCH_REFRESH =
    60UL * 60UL * 1000UL;





// ===== FETCH MATCH =====
String getNextMatch() {
    if (WiFi.status() != WL_CONNECTED) return "No WiFi|--:--|---";

    HTTPClient http;
    http.begin("https://api.football-data.org/v4/teams/397/matches?status=SCHEDULED&limit=1");
    http.addHeader("X-Auth-Token", API_KEY);

    int code = http.GET();
    if (code != 200) {
        http.end();
        return "API Error|--:--|---";
    }

    String payload = http.getString();
    http.end();

    DynamicJsonDocument doc(4096);
    if (deserializeJson(doc, payload)) {
        return "Parse Error|--:--|---";
    }

    JsonObject match = doc["matches"][0];

    String home = match["homeTeam"]["shortName"] | "Home";
    String away = match["awayTeam"]["shortName"] | "Away";
    String utc = match["utcDate"] | "";

    // ⚠️ IMPORTANT: match your actual API value
    bool isHomeBrighton = home.indexOf("Brighton") >= 0;
    String opponent = isHomeBrighton ? away : home;

    int hour = utc.substring(11, 13).toInt() - 4;
    if (hour < 0) hour += 24;
    int minute = utc.substring(14, 16).toInt();

    String ampm = (hour >= 12) ? "PM" : "AM";
    int displayHour = hour % 12;
    if (displayHour == 0) displayHour = 12;

    char timeStr[10];
    sprintf(timeStr, "%d:%02d %s", displayHour, minute, ampm.c_str());

    String date = utc.substring(5, 10); // MM-DD

    return opponent + "|" + String(timeStr) + "|" + date;
}


String getCachedMatch() {

    if (
        cachedMatch == "" ||
        millis() - lastMatchFetch > MATCH_REFRESH
    ) {

        cachedMatch = getNextMatch();
        lastMatchFetch = millis();
    }

    return cachedMatch;
}

void fetchLiveMatch() {

    matchLive = false;

    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    HTTPClient http;

    http.begin(
        "https://api.football-data.org/v4/teams/397/matches?status=LIVE"
    );

    http.addHeader("X-Auth-Token", API_KEY);

    int code = http.GET();

    if (code != 200) {
        http.end();
        return;
    }

    String payload = http.getString();
    http.end();

    DynamicJsonDocument doc(8192);

    if (deserializeJson(doc, payload)) {
        return;
    }

    JsonArray matches = doc["matches"];

    if (matches.size() == 0) {
        return;
    }

    JsonObject match = matches[0];

    String home = match["homeTeam"]["shortName"] | "HOME";
    String away = match["awayTeam"]["shortName"] | "AWAY";

    int homeGoals = match["score"]["fullTime"]["home"] | 0;
    int awayGoals = match["score"]["fullTime"]["away"] | 0;

    String minute =
        String((int)match["minute"]) + "'";

    String homeAbbr = home.substring(0, 3);
    String awayAbbr = away.substring(0, 3);

    homeAbbr.toUpperCase();
    awayAbbr.toUpperCase();

    liveScoreLine =
        homeAbbr + " " +
        String(homeGoals) +
        "-" +
        String(awayGoals) +
        " " +
        awayAbbr;

    liveMinuteLine = minute;

    matchLive = true;
}

void fetchStandings() {

    if (
        millis() - lastStandingsFetch < STANDINGS_REFRESH &&
        tableTeam[0] != ""
    ) {
        return;
    }

    
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    HTTPClient http;

    http.begin("https://api.football-data.org/v4/competitions/PL/standings");
    http.addHeader("X-Auth-Token", API_KEY);

    int code = http.GET();

    if (code != 200) {
        http.end();
        return;
    }

    String payload = http.getString();
    http.end();

    DynamicJsonDocument doc(32768);

    DeserializationError error = deserializeJson(doc, payload);

    if (error) {
        return;
    }

    JsonArray table = doc["standings"][0]["table"];

    int brightonIndex = -1;

    // ===== FIND BRIGHTON =====
    for (int i = 0; i < table.size(); i++) {

        String teamName = table[i]["team"]["shortName"] | "";

        if (teamName.indexOf("Brighton") >= 0) {
            brightonIndex = i;
            break;
        }
    }

    if (brightonIndex == -1) {
        return;
    }

    // ===== WINDOWING =====
    int start = brightonIndex - 2;

    if (start < 0) {
        start = 0;
    }

    if (start > table.size() - 5) {
        start = table.size() - 5;
    }

    // ===== STORE DISPLAY ROWS =====
    for (int i = 0; i < 5; i++) {

        JsonObject teamObj = table[start + i];

        int position = teamObj["position"];
        int points = teamObj["points"];

        String name = teamObj["team"]["shortName"] | "---";

        // ===== ABBREVIATIONS =====
        String abbr;

        if (name.indexOf("Manchester City") >= 0 || name.indexOf("Man City") >= 0) {
            abbr = "MCI";
        }
        else if (name.indexOf("Manchester United") >= 0 || name.indexOf("Man United") >= 0) {
            abbr = "MUN";
        }
        else if (name.indexOf("Brighton") >= 0) {
            abbr = "BHA";
        }
        else if (name.indexOf("Newcastle") >= 0) {
            abbr = "NEW";
        }
        else if (name.indexOf("Tottenham") >= 0) {
            abbr = "TOT";
        }
        else if (name.indexOf("Wolver") >= 0) {
            abbr = "WOL";
        }
        else if (name.indexOf("Chelsea") >= 0) {
            abbr = "CHE";
        }
        else if (name.indexOf("Liverpool") >= 0) {
            abbr = "LIV";
        }
        else if (name.indexOf("Arsenal") >= 0) {
            abbr = "ARS";
        }
        else if (name.indexOf("Villa") >= 0) {
            abbr = "AVL";
        }
        else {
            abbr = name.substring(0, min(3, (int)name.length()));
            abbr.toUpperCase();
        }

        tablePos[i] = String(position);
        tableTeam[i] = abbr;
        tablePts[i] = String(points);
    }

    lastStandingsFetch = millis();
}

// ===== DRAW FUNCTION =====
void drawMatchScreen(String match) {
    int first = match.indexOf('|');
    int second = match.indexOf('|', first + 1);

    String opponent = match.substring(0, first);
    String time = match.substring(first + 1, second);
    String date = match.substring(second + 1);

    epd_poweron();
    delay(10);

    epd_clear();
    memset(framebuffer, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);

    // ===== CENTER CALC =====
    int centerX = EPD_WIDTH / 2;

    // ===== LOGO SETUP =====
    uint8_t* leftLogo = (uint8_t*)brighton;
    uint8_t* rightLogo = NULL;

    // Add mappings as needed
    if (opponent.indexOf("Ars") >= 0) {
        rightLogo = (uint8_t*)arsenal;
    }
    if (opponent.indexOf("Aston") >= 0) {
        rightLogo = (uint8_t*)aston_villa;
    }
    if (opponent.indexOf("Bour") >= 0) {
        rightLogo = (uint8_t*)bournemouth;
    }
    if (opponent.indexOf("Bren") >= 0) {
        rightLogo = (uint8_t*)brentford;
    }
    if (opponent.indexOf("Burn") >= 0) {
        rightLogo = (uint8_t*)burnley;
    }
    if (opponent.indexOf("Chel") >= 0) {
        rightLogo = (uint8_t*)chelsea;
    }
    if (opponent.indexOf("Crys") >= 0) {
        rightLogo = (uint8_t*)crystal_palace;
    }
    if (opponent.indexOf("Ever") >= 0) {
        rightLogo = (uint8_t*)everton;
    }
    if (opponent.indexOf("Fulh") >= 0) {
        rightLogo = (uint8_t*)fulham;
    }
    if (opponent.indexOf("Leeds") >= 0) {
        rightLogo = (uint8_t*)leeds;
    }
    if (opponent.indexOf("Liver") >= 0) {
        rightLogo = (uint8_t*)liverpool;
    }
    if (opponent.indexOf("Luton") >= 0) {
        rightLogo = (uint8_t*)luton;
    }
    if (opponent.indexOf("Man C") >= 0) {
        rightLogo = (uint8_t*)man_city;
    }
    if (opponent.indexOf("Man U") >= 0) {
        rightLogo = (uint8_t*)man_utd;
    }
    if (opponent.indexOf("Newc") >= 0) {
        rightLogo = (uint8_t*)newcastle;
    }
    if (opponent.indexOf("Nott") >= 0) {
        rightLogo = (uint8_t*)nottingham_forest;
    }
    if (opponent.indexOf("Shef") >= 0) {
        rightLogo = (uint8_t*)sheffield_utd;
    }
    if (opponent.indexOf("Tott") >= 0) {
        rightLogo = (uint8_t*)tottenham;
    }
    if (opponent.indexOf("West H") >= 0) {
        rightLogo = (uint8_t*)west_ham;
    }
    if (opponent.indexOf("Wol") >= 0) {
        rightLogo = (uint8_t*)wolves;
    }
    
    // ===== DRAW LOGOS =====
    Rect_t leftLogoArea = {
        .x = centerX - 240,
        .y = 100,
        .width = BRIGHTON_WIDTH,
        .height = BRIGHTON_HEIGHT
    };

    Rect_t rightLogoArea = {
        .x = centerX + 140,
        .y = 100,
        .width = BRIGHTON_WIDTH,
        .height = BRIGHTON_HEIGHT
    };

    epd_draw_grayscale_image(leftLogoArea, leftLogo);

    if (rightLogo) {
        epd_draw_grayscale_image(rightLogoArea, rightLogo);
    }

    // ===== TEXT =====
    int32_t x = centerX - 95;
    int32_t y = 180;

    String awayAbbrev;
    if (opponent.length() >= 3) {
        awayAbbrev = opponent.substring(0, 3);
    } else {
        awayAbbrev = opponent;
    }    

    awayAbbrev.toUpperCase();
    String vsLine = "BHA vs " + awayAbbrev;

    writeln((GFXfont *)&FiraSans, vsLine.c_str(), &x, &y, framebuffer);

    // TIME
    y += 120;
    x = centerX - 100;
    writeln((GFXfont *)&FiraSans, time.c_str(), &x, &y, framebuffer);

    // DATE
    y += 100;
    x = centerX - 80;
    writeln((GFXfont *)&FiraSans, date.c_str(), &x, &y, framebuffer);

    // ===== PUSH TO DISPLAY =====
    epd_draw_grayscale_image(epd_full_screen(), framebuffer);
    epd_poweroff_all();
}

void drawLiveMatchScreen() {

    epd_poweron();
    delay(10);

    epd_clear();
    memset(framebuffer, 0xFF,
        EPD_WIDTH * EPD_HEIGHT / 2);

    int centerX = EPD_WIDTH / 2;

    int32_t x = centerX - 170;
    int32_t y = 180;

    writeln(
        (GFXfont *)&FiraSans,
        "LIVE",
        &x,
        &y,
        framebuffer
    );

    y += 140;
    x = centerX - 210;

    writeln(
        (GFXfont *)&FiraSans,
        liveScoreLine.c_str(),
        &x,
        &y,
        framebuffer
    );

    y += 120;
    x = centerX - 60;

    writeln(
        (GFXfont *)&FiraSans,
        liveMinuteLine.c_str(),
        &x,
        &y,
        framebuffer
    );

    epd_draw_grayscale_image(
        epd_full_screen(),
        framebuffer
    );

    epd_poweroff_all();
}

void drawTableScreen() {

    epd_poweron();
    delay(10);

    epd_clear();
    memset(framebuffer, 0xFF, EPD_WIDTH * EPD_HEIGHT / 2);

    // ===== TITLE =====
    int32_t x = 150;
    int32_t y = 60;

    writeln(
        (GFXfont *)&FiraSans,
        "TABLE",
        &x,
        &y,
        framebuffer
    );

    // ===== COLUMN POSITIONS =====
    int posX  = 80;
    int teamX = 170;
    int ptsX  = 380;

    // ===== START Y =====
    y = 140;

    for (int i = 0; i < 5; i++) {

        // ===== BRIGHTON HIGHLIGHT =====
        if (tableTeam[i] == "BHA") {

            epd_draw_rect(
                50,
                y - 40,
                420,
                55,
                0x00,
                framebuffer
            );
        }

        // POSITION
        x = posX;
        writeln(
            (GFXfont *)&FiraSans,
            tablePos[i].c_str(),
            &x,
            &y,
            framebuffer
        );

        // TEAM
        x = teamX;
        writeln(
            (GFXfont *)&FiraSans,
            tableTeam[i].c_str(),
            &x,
            &y,
            framebuffer
        );

        // POINTS
        x = ptsX;
        writeln(
            (GFXfont *)&FiraSans,
            tablePts[i].c_str(),
            &x,
            &y,
            framebuffer
        );

        y += 70;
    }

    epd_draw_grayscale_image(epd_full_screen(), framebuffer);
    epd_poweroff_all();
}

void showMatch(Button2 &b)
{
    fetchLiveMatch();

    if (matchLive) {

        drawLiveMatchScreen();
    }
    else {

        String match = getCachedMatch();
        drawMatchScreen(match);
    }
}

void showTable(Button2 &b)
{
    fetchStandings();
    drawTableScreen();
}

// ===== SETUP =====
void setup() {

    Serial.begin(115200);

    
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }

    framebuffer = (uint8_t *)ps_calloc(
        sizeof(uint8_t),
        EPD_WIDTH * EPD_HEIGHT / 2
    );
    
    if (!framebuffer) {
        Serial.println("FRAMEBUFFER FAILED");
        while (1);
    }
    epd_init();

    fetchStandings();

    btnMatch.setPressedHandler(showMatch);
    btnTable.setPressedHandler(showTable);

    String match = getCachedMatch();
    drawMatchScreen(match);
    
}


// ===== LOOP =====
void loop() {

    btnMatch.loop();
    btnTable.loop();

    delay(10);
}

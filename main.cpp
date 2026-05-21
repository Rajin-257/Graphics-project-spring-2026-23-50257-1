#include <iostream>
#include <GL/glut.h>
#include <math.h>
#include <cstdlib>
#include <ctime>

using namespace std;
#define PI 3.14159265f

const float kRoad1Top = 0.25f;
const float kSceneOriginalGroundY = 0.48f;
const float kSceneYOffset = kRoad1Top - kSceneOriginalGroundY - 0.01f;

// Cars on lower road (pickup + private sedan)
const float kLowerRoadTop = -0.64f;
/* Separate lanes so both cars can go the same way without overlapping. */
const float kPickupLaneLtrY  = -0.72f;
const float kPrivateLaneLtrY = -0.78f;
const float kPickupLaneRtlY  = -0.9f;
const float kPrivateLaneRtlY = -0.96f;
const float kCarSpawnLeft  = -1.5f;
const float kCarSpawnRight =  1.5f;
const float kCarExitRight  =  2.0f;
const float kCarExitLeft   = -1.5f;
GLfloat pickup_car_position  = kCarSpawnLeft;
GLfloat private_car_position = kCarSpawnRight;
GLfloat pickup_car_speed  = 0.015f;
GLfloat private_car_speed = 0.013f;
float car_base_speed = 0.014f;
static bool cars_rng_ready = false;

static void respawn_car_random(GLfloat* position, GLfloat* speed)
{
    const float baseMag = car_base_speed * (0.88f + (rand() % 5) * 0.04f);
    if (rand() % 2 == 0) {
        *position = kCarSpawnLeft;
        *speed = baseMag;
    } else {
        *position = kCarSpawnRight;
        *speed = -baseMag;
    }
}

static bool car_exited_screen(GLfloat position, GLfloat speed)
{
    if (speed > 0.0f) {
        return position > kCarExitRight;
    }
    return position < kCarExitLeft;
}

static void adjust_all_car_speeds(float deltaMag)
{
    GLfloat* speeds[2] = { &pickup_car_speed, &private_car_speed };
    for (int i = 0; i < 2; i++) {
        const float sign = (*speeds[i] < 0.0f) ? -1.0f : 1.0f;
        float mag = fabsf(*speeds[i]) + deltaMag;
        if (mag < 0.002f) {
            mag = 0.002f;
        }
        *speeds[i] = sign * mag;
    }
}

// Train animation
GLfloat train_position = -1.5f;
GLfloat train_speed = 0.008f;
float train_base_speed = 0.008f;
bool is_train_moving = true;

// Bus animation
GLfloat bus_position = -1.5f;
GLfloat bus_speed = 0.005f;
float bus_base_speed = 0.005f;
bool is_bus_moving = true; // Control flag for the bus

static const float kBusSpeedStep   = 0.001f;
static const float kBusSpeedMin    = 0.001f;
static const float kBusSpeedMax    = 0.025f;
static const float kTrainSpeedStep = 0.001f;
static const float kTrainSpeedMin  = 0.002f;
static const float kTrainSpeedMax  = 0.030f;

static void adjust_bus_speed(float delta)
{
    bus_base_speed += delta;
    if (bus_base_speed < kBusSpeedMin) {
        bus_base_speed = kBusSpeedMin;
    }
    if (bus_base_speed > kBusSpeedMax) {
        bus_base_speed = kBusSpeedMax;
    }
    bus_speed = bus_base_speed;
}

static void adjust_train_speed(float delta)
{
    train_base_speed += delta;
    if (train_base_speed < kTrainSpeedMin) {
        train_base_speed = kTrainSpeedMin;
    }
    if (train_base_speed > kTrainSpeedMax) {
        train_base_speed = kTrainSpeedMax;
    }
    train_speed = train_base_speed;
}

// Cloud animation & seasons
GLfloat cloud_position = -1.8f;
GLfloat cloud_speed = 0.003f;
static int cloud_season = 0;

struct CloudSeasonProfile {
    const char* name;
    float skyTopR, skyTopG, skyTopB;
    float skyBotR, skyBotG, skyBotB;
    int cloudR, cloudG, cloudB;
    float cloudSpeed;
    float cloudScale;
    int cloudCount;
    bool showSun;
    int sunR, sunG, sunB;
    bool hasRain;
};

static const CloudSeasonProfile kCloudSeasons[] = {
    { "Summer", 0.52f, 0.80f, 0.92f, 0.70f, 0.85f, 0.95f, 255, 255, 255, 0.003f, 1.00f, 3, true,  255, 255,   0, false },
    { "Night",  0.02f, 0.03f, 0.12f, 0.06f, 0.08f, 0.20f,  90,  95, 110, 0.002f, 0.92f, 2, true,  220, 225, 190, false },
    { "Winter", 0.72f, 0.86f, 0.98f, 0.86f, 0.92f, 1.00f, 255, 255, 255, 0.003f, 1.00f, 0, true,  255, 248, 220, false },
    { "Rain",   0.38f, 0.44f, 0.52f, 0.50f, 0.55f, 0.62f, 155, 162, 172, 0.006f, 1.28f, 8, false,   0,   0,   0, true  }
};
static const int kCloudSeasonCount = 4;
static const int kNightSeasonIndex = 1;

static bool is_night_season(void)
{
    return cloud_season == kNightSeasonIndex;
}

static const float kLamppostX[] = { -0.82f, -0.41f, 0.0f, 0.41f, 0.82f };
static const int kLamppostCount = 5;

static const float kCloudLayouts[8][3] = {
    {-0.62f, 0.84f, 1.0125f},
    { 0.08f, 0.78f, 1.1250f},
    { 0.72f, 0.86f, 0.9375f},
    {-0.28f, 0.72f, 0.9750f},
    { 0.48f, 0.90f, 1.0500f},
    {-0.88f, 0.76f, 1.0000f},
    {-0.15f, 0.82f, 1.1800f},
    { 0.58f, 0.70f, 1.2200f}
};

static GLfloat rain_offset = 0.0f;
static float scene_aspect = 1.0f;

static const float kRiverBottomNormalY = -0.40f;
static const float kRiverBottomMinY    = -0.62f;
static const float kRiverTopNormalY    =  0.05f;
static const float kRiverTopMaxY       =  0.20f;
static float river_top_y    = kRiverTopNormalY;
static float river_bottom_y = kRiverBottomNormalY;
static const float kRiverRiseRate  = 0.00035f;
static const float kRiverDrainRate = 0.00055f;

static void apply_cloud_season(int season)
{
    cloud_season = season % kCloudSeasonCount;
    cloud_speed = kCloudSeasons[cloud_season].cloudSpeed;
}

static void next_cloud_season(void)
{
    apply_cloud_season(cloud_season + 1);
    cout << "Cloud season: " << kCloudSeasons[cloud_season].name << endl;
}

GLfloat wave_offset = 0.0f;
GLfloat wave_speed = 0.02f;

const float kBoatLaneLtrY0   = -0.11f;
const float kBoatLaneLtrY1   = -0.19f;
const float kBoatLaneRtlY0   = -0.25f;
const float kBoatLaneRtlY1   = -0.33f;
const float kBoatLaneTopY    =  0.05f;
const float kBoatSpawnLeft   = -1.45f;
const float kBoatSpawnRight  =  1.45f;
const float kBoatExitLeft    = -1.55f;
const float kBoatExitRight   =  1.55f;
static const int kBoatCount  = 5;
static const float kBoatLaneForBoat[kBoatCount] = {
    kBoatLaneRtlY0, kBoatLaneRtlY1, kBoatLaneLtrY0, kBoatLaneLtrY1, kBoatLaneTopY
};
float boat_position[kBoatCount] = { 1.10f,  0.35f, -1.05f, -0.25f,  0.70f };
float boat_speed[kBoatCount]    = {-0.007f,-0.006f, 0.007f,  0.006f, -0.006f };
float speedboat_speed = 0.007f;
bool is_boat_moving = true;
bool is_top_boat_moving = true;
static const int kTopBoatIndex = 4;
static bool boats_rng_ready = false;

const float kTurbineGrassBottom = -0.64f;
const float kTurbineGrassTop    = -0.40f;
const float kTurbineY           = -0.36f;
const float kTurbineX           = -0.58f;
GLfloat turbine_blade_angle     = 0.0f;
GLfloat turbine_rotation_speed  = 2.8f;
bool is_turbine_rotating        = true;

static bool boat_is_active(int index)
{
    if (index == kTopBoatIndex) {
        return is_top_boat_moving;
    }
    return is_boat_moving;
}


// --- Drawing Helpers ---
int triangleAmount = 500;
float twicePi = 2.0f * PI;
void draw_circle(GLfloat cx, GLfloat cy, GLfloat radius, int r, int g, int b)
{
    glColor3ub(r,g,b);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for(int i = 0; i <= triangleAmount; i++)
    {
        glVertex2f(
            cx + (radius * cos(i * twicePi / triangleAmount)),
            cy + (radius * sin(i * twicePi / triangleAmount))
        );
    }
    glEnd();
}

static void draw_night_stars(void)
{
    static const float kStars[][2] = {
        {-0.82f, 0.94f}, {-0.55f, 0.88f}, {-0.30f, 0.96f}, {-0.08f, 0.90f},
        { 0.18f, 0.93f}, { 0.42f, 0.87f}, { 0.65f, 0.95f}, { 0.85f, 0.89f},
        {-0.68f, 0.82f}, { 0.05f, 0.84f}, { 0.52f, 0.81f}
    };
    int i;

    if (cloud_season != kNightSeasonIndex) {
        return;
    }

    for (i = 0; i < 11; i++) {
        draw_circle(kStars[i][0], kStars[i][1], 0.0045f, 255, 255, 255);
    }
}

void draw_sun() {
    const CloudSeasonProfile& s = kCloudSeasons[cloud_season];
    float radius = 0.08f;

    if (!s.showSun) {
        return;
    }
    if (cloud_season == kNightSeasonIndex) {
        radius = 0.055f; /* moon */
    }
    draw_circle(0.88f, 0.88f, radius, s.sunR, s.sunG, s.sunB);
}

/* Fluffy cloud from overlapping puffs (scale ~1.0 ≈ 0.17 wide). */
static void draw_cloud_cluster(float cx, float cy, float scale, int r, int g, int b)
{
    const float spreadX = 0.05625f * scale;
    const float spreadY = 0.0225f * scale;
    const float rLarge  = 0.0465f * scale;
    const float rMid    = 0.039f * scale;
    const float rSmall  = 0.0315f * scale;

    draw_circle(cx - spreadX,       cy,              rLarge, r, g, b);
    draw_circle(cx,                 cy + spreadY,    rLarge, r, g, b);
    draw_circle(cx + spreadX,       cy,              rLarge, r, g, b);
    draw_circle(cx - spreadX * 0.5f, cy - spreadY,  rMid,   r, g, b);
    draw_circle(cx + spreadX * 0.5f, cy - spreadY,  rMid,   r, g, b);
    draw_circle(cx + spreadX * 1.15f, cy - spreadY * 0.4f, rSmall, r, g, b);
    draw_circle(cx - spreadX * 1.1f,  cy - spreadY * 0.35f, rSmall, r, g, b);
}

void draw_clouds() {
    const CloudSeasonProfile& season = kCloudSeasons[cloud_season];
    int i;

    glPushMatrix();
    glTranslatef(cloud_position, 0.0f, 0.0f);

    for (i = 0; i < season.cloudCount; i++) {
        const float scale = kCloudLayouts[i][2] * season.cloudScale;
        draw_cloud_cluster(
            kCloudLayouts[i][0], kCloudLayouts[i][1], scale,
            season.cloudR, season.cloudG, season.cloudB
        );
    }

    glPopMatrix();
}

static void scene_ortho_bounds(float* xMin, float* xMax, float* yMin, float* yMax)
{
    if (scene_aspect >= 1.0f) {
        *xMin = -scene_aspect;
        *xMax = scene_aspect;
        *yMin = -1.0f;
        *yMax = 1.0f;
    } else {
        *xMin = -1.0f;
        *xMax = 1.0f;
        *yMin = -1.0f / scene_aspect;
        *yMax = 1.0f / scene_aspect;
    }
}

static void draw_night_overlay(void)
{
    float xMin, xMax, yMin, yMax;

    if (!is_night_season()) {
        return;
    }

    scene_ortho_bounds(&xMin, &xMax, &yMin, &yMax);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.02f, 0.03f, 0.10f, 0.68f);
    glBegin(GL_QUADS);
    glVertex2f(xMin, yMin);
    glVertex2f(xMax, yMin);
    glVertex2f(xMax, yMax);
    glVertex2f(xMin, yMax);
    glEnd();
    glDisable(GL_BLEND);
}

static void draw_lamppost_light(float lampX, float lampY, float roadCenterY)
{
    const float beamHalfH = 0.040f;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    /* Beam aimed at vertical center of the road */
    glColor4f(1.0f, 0.90f, 0.45f, 0.28f);
    glBegin(GL_TRIANGLES);
    glVertex2f(lampX, lampY);
    glVertex2f(lampX - 0.15f, roadCenterY - beamHalfH);
    glVertex2f(lampX + 0.15f, roadCenterY + beamHalfH);
    glEnd();

    glDisable(GL_BLEND);
}

static void draw_headlight_beam(float frontX, float lampY, bool pointLeft)
{
    const float beamLen = 0.17f;
    const float beamSpread = 0.014f;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 0.96f, 0.72f, 0.34f);
    glBegin(GL_TRIANGLES);
    if (pointLeft) {
        glVertex2f(frontX, lampY);
        glVertex2f(frontX - beamLen, lampY - beamSpread);
        glVertex2f(frontX - beamLen, lampY + beamSpread);
    } else {
        glVertex2f(frontX, lampY);
        glVertex2f(frontX + beamLen, lampY - beamSpread);
        glVertex2f(frontX + beamLen, lampY + beamSpread);
    }
    glEnd();
    glDisable(GL_BLEND);
}

static void draw_vehicle_headlights(float frontX, bool pointLeft,
                                    float lampY1, float lampY2)
{
    if (!is_night_season()) {
        return;
    }
    draw_headlight_beam(frontX, lampY1, pointLeft);
    draw_headlight_beam(frontX, lampY2, pointLeft);
}

static void draw_vehicle_headlight_single(float frontX, bool pointLeft, float lampY)
{
    if (!is_night_season()) {
        return;
    }
    draw_headlight_beam(frontX, lampY, pointLeft);
}

static void draw_night_vehicle_headlights(void)
{
    int i;

    if (!is_night_season()) {
        return;
    }

    /* Pickup truck */
    {
        const bool facingLeft = pickup_car_speed < 0.0f;
        const float carLen = 0.26f;
        const float wheelR = 0.028f;
        const float bodyH = 0.048f;
        const float laneY = facingLeft ? kPickupLaneRtlY : kPickupLaneLtrY;
        const float frontX = facingLeft ? pickup_car_position : pickup_car_position + carLen;
        const float y0 = laneY + wheelR;

        draw_vehicle_headlights(frontX, facingLeft, y0 + 0.020f, y0 + bodyH - 0.010f);
    }

    /* Private car */
    {
        const bool facingLeft = private_car_speed < 0.0f;
        const float carLen = 0.22f;
        const float wheelR = 0.026f;
        const float bodyH = 0.045f;
        const float laneY = facingLeft ? kPrivateLaneRtlY : kPrivateLaneLtrY;
        const float frontX = facingLeft ? private_car_position : private_car_position + carLen;
        const float y0 = laneY + wheelR;

        draw_vehicle_headlights(frontX, facingLeft, y0 + 0.018f, y0 + bodyH - 0.008f);
    }

    /* Bus (moves +x; front bumper at local x = -0.66, beams forward/right) */
    {
        const float busFrontLocalX = -0.66f;
        const float frontX = bus_position + busFrontLocalX;
        const float yBase = kSceneYOffset;

        draw_vehicle_headlights(frontX, false,
                                yBase + 0.478f, yBase + 0.512f);
    }

    /* Speedboats — one headlight at bow */
    for (i = 0; i < kBoatCount; i++) {
        const bool movingRight = boat_speed[i] > 0.0f;
        const float boatLen = 0.28f;
        const float laneY = kBoatLaneForBoat[i];
        const float frontX = movingRight ? boat_position[i] + boatLen
                                         : boat_position[i];
        const bool pointLeft = !movingRight;

        if (!boat_is_active(i)) {
            continue;
        }
        draw_vehicle_headlight_single(frontX, pointLeft, laneY + 0.020f);
    }
}

static void draw_lamppost(float x, float baseY, float poleH, float roadCenterY)
{
    const float poleW  = 0.007f;
    const float topY   = baseY + poleH;
    const float armY   = topY - 0.018f;
    const float armEnd = x + 0.038f;
    const float lampY  = armY + 0.006f;

    if (is_night_season()) {
        glColor3f(0.14f, 0.14f, 0.16f);
    } else {
        glColor3f(0.30f, 0.30f, 0.33f);
    }

    glBegin(GL_QUADS);
    glVertex2f(x - poleW, baseY);
    glVertex2f(x + poleW, baseY);
    glVertex2f(x + poleW, topY);
    glVertex2f(x - poleW, topY);
    glEnd();

    glBegin(GL_QUADS);
    glVertex2f(x - poleW * 0.6f, armY);
    glVertex2f(armEnd, armY);
    glVertex2f(armEnd, armY + 0.006f);
    glVertex2f(x - poleW * 0.6f, armY + 0.006f);
    glEnd();

    if (is_night_season()) {
        glColor3f(0.22f, 0.22f, 0.24f);
    } else {
        glColor3f(0.38f, 0.38f, 0.40f);
    }
    draw_circle(armEnd, lampY, 0.011f, 45, 45, 48);

    if (is_night_season()) {
        draw_lamppost_light(armEnd, lampY, roadCenterY);
    }
}

static void draw_lampposts_all_roads(void)
{
    const float road1Bottom = 0.10f;
    const float road1Top    = kRoad1Top; /* 0.25 */
    const float road1MidY  = (road1Bottom + road1Top) * 0.5f;
    const float road1PoleH  = 0.24f;
    const float road2Bottom = -1.00f;
    const float road2Top    = -0.64f;
    const float road2MidY  = (road2Bottom + road2Top) * 0.5f;
    const float road2PoleH  = 0.22f;
    int i;

    for (i = 0; i < kLamppostCount; i++) {
        draw_lamppost(kLamppostX[i], road1Top, road1PoleH, road1MidY);
    }
    for (i = 0; i < kLamppostCount; i++) {
        draw_lamppost(kLamppostX[i], road2Top, road2PoleH, road2MidY);
    }
}

static void lamppost_lights_all_roads(void)
{
    const float road1MidY  = (0.10f + kRoad1Top) * 0.5f;
    const float road2MidY  = (-1.00f + -0.64f) * 0.5f;
    int i;

    if (!is_night_season()) {
        return;
    }

    for (i = 0; i < kLamppostCount; i++) {
        draw_lamppost_light(kLamppostX[i] + 0.038f, kRoad1Top - 0.018f + 0.006f, road1MidY);
    }
    for (i = 0; i < kLamppostCount; i++) {
        draw_lamppost_light(kLamppostX[i] + 0.038f, -0.64f - 0.018f + 0.006f, road2MidY);
    }
}

static void rain_screen_bounds(float* xMin, float* xMax, float* yMin, float* yMax)
{
    scene_ortho_bounds(xMin, xMax, yMin, yMax);
}

static void draw_rain(void)
{
    const CloudSeasonProfile& season = kCloudSeasons[cloud_season];
    float xMin, xMax, yMin, yMax;
    float xSpan, ySpan, xStep, yStep;
    int row, col;

    if (!season.hasRain) {
        return;
    }

    rain_screen_bounds(&xMin, &xMax, &yMin, &yMax);
    xSpan = xMax - xMin;
    ySpan = yMax - yMin;

    /* Dense grid so rain fills the full ortho view (any window aspect). */
    const int cols = (int)(28 * scene_aspect + 18);
    const int rows = 32;
    xStep = xSpan / (float)cols;
    yStep = ySpan / (float)rows;

    glColor3f(0.48f, 0.56f, 0.68f);
    glLineWidth(1.1f);
    glBegin(GL_LINES);
    for (row = 0; row <= rows; row++) {
        for (col = 0; col <= cols; col++) {
            if ((row + col) % 2 != 0) {
                continue;
            }
            const float xJitter = ((col * 17 + row * 31) % 7) * 0.0018f * xSpan;
            const float x = xMin + col * xStep + xJitter;
            const float phase = row * 0.41f + col * 0.23f;
            const float yTop = yMax - fmodf(phase + rain_offset * 0.42f, ySpan);
            const float dropLen = ySpan * (0.028f + (row % 3) * 0.006f);
            const float xSlant = xStep * 0.35f;

            glVertex2f(x, yTop);
            glVertex2f(x - xSlant, yTop - dropLen);
        }
    }
    glEnd();
    glLineWidth(1.0f);
}


void sky()
{
    const CloudSeasonProfile& season = kCloudSeasons[cloud_season];

    glBegin(GL_QUADS);
    glColor3f(season.skyTopR, season.skyTopG, season.skyTopB);
    glVertex2f(1.0f, 1.0f);
    glVertex2f(-1.0f, 1.0f);
    glColor3f(season.skyBotR, season.skyBotG, season.skyBotB);
    glVertex2f(-1.0f, 0.25f);
    glVertex2f(1.0f, 0.25f);
    glEnd();
}



void aiub_d()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    glBegin(GL_QUADS);
    glColor3f(0.90,0.95,1.00);
    glVertex2f(-0.55, 0.48);
    glVertex2f(-0.5, 0.48);
    glVertex2f(-0.5 ,0.85);
    glVertex2f(-0.55, 0.84);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.70,0.75,1.00);
    glVertex2f(-0.549, 0.48);
    glVertex2f(-0.505, 0.48);
    glVertex2f(-0.505 ,0.845);
    glVertex2f(-0.549, 0.835);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(-0.5, 0.48);
    glVertex2f(-0.2, 0.48);
    glVertex2f(-0.2 ,0.85);
    glVertex2f(-0.5, 0.85);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.50,0.33,0.00);
    glVertex2f(-0.2, 0.48);
    glVertex2f(-0.15, 0.48);
    glVertex2f(-0.15,0.90);
    glVertex2f(-0.2, 0.90);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.30,0.20,0.00);
    glVertex2f(-0.15, 0.48);
    glVertex2f(-0.13, 0.48);
    glVertex2f(-0.13,0.86);
    glVertex2f(-0.15, 0.90);
    glEnd();

    //---Windows AIUB---
    glBegin(GL_QUADS);
    glColor3f(0.07f,0.0f,0.20f);
    glVertex2f(-0.195, 0.48);
    glVertex2f(-0.174, 0.48);
    glVertex2f(-0.174,0.57);
    glVertex2f(-0.195, 0.570);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.07f,0.0f,0.20f);
    glVertex2f(-0.195, 0.58);
    glVertex2f(-0.175, 0.58);
    glVertex2f(-0.175,0.67);
    glVertex2f(-0.195, 0.670);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.07f,0.0f,0.20f);
    glVertex2f(-0.173, 0.58);
    glVertex2f(-0.152, 0.58);
    glVertex2f(-0.152,0.670);
    glVertex2f(-0.173, 0.670);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.07f,0.0f,0.20f);
    glVertex2f(-0.195, 0.68);
    glVertex2f(-0.174, 0.68);
    glVertex2f(-0.174,0.77);
    glVertex2f(-0.195, 0.770);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.07f,0.0f,0.20f);
    glVertex2f(-0.173, 0.68);
    glVertex2f(-0.152, 0.68);
    glVertex2f(-0.152,0.770);
    glVertex2f(-0.173, 0.770);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.07f,0.0f,0.20f);
    glVertex2f(-0.173, 0.78);
    glVertex2f(-0.152, 0.78);
    glVertex2f(-0.152,0.870);
    glVertex2f(-0.173, 0.870);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.07f,0.0f,0.20f);
    glVertex2f(-0.195, 0.78);
    glVertex2f(-0.174, 0.78);
    glVertex2f(-0.174,0.87);
    glVertex2f(-0.195, 0.870);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.40,0.50,1.00);
    glVertex2f(-0.5, 0.78);
    glVertex2f(-0.2, 0.78);
    glVertex2f(-0.2 ,0.83);
    glVertex2f(-0.5, 0.83);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.40,0.50,1.00);
    glVertex2f(-0.5, 0.7);
    glVertex2f(-0.2, 0.7);
    glVertex2f(-0.2 ,0.75);
    glVertex2f(-0.5, 0.75);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.40,0.50,1.00);
    glVertex2f(-0.5, 0.61);
    glVertex2f(-0.2, 0.61);
    glVertex2f(-0.2 ,0.66);
    glVertex2f(-0.5, 0.66);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.40,0.50,1.00);
    glVertex2f(-0.5, 0.54);
    glVertex2f(-0.2, 0.54);
    glVertex2f(-0.2 ,0.58);
    glVertex2f(-0.5, 0.58);
    glEnd();

    glPopMatrix();
}

static void draw_vehicle_wheels(float rearAxle, float frontAxle, float wheelR)
{
    draw_circle(rearAxle, wheelR, wheelR, 30, 30, 30);
    draw_circle(rearAxle, wheelR, wheelR * 0.40f, 155, 155, 155);
    draw_circle(frontAxle, wheelR, wheelR, 30, 30, 30);
    draw_circle(frontAxle, wheelR, wheelR * 0.40f, 155, 155, 155);
}

void draw_pickup_car(GLfloat xPos, bool facingLeft)
{
    const float carLen     = 0.26f;
    const float bodyH      = 0.050f;
    const float cabH       = 0.046f;
    const float bedWallH   = 0.034f;
    const float wheelR     = 0.028f;

    const float y0       = wheelR;
    const float yRail    = y0 + 0.007f;
    const float yBody    = y0 + bodyH;
    const float bedEnd   = carLen * 0.46f;
    const float cabEnd   = carLen * 0.96f;
    const float bedTop   = yBody + bedWallH;
    const float cabTop   = yBody + cabH;
    const float rearAxle = carLen * 0.22f;
    const float frontAxle = carLen * 0.80f;

    const float laneY = facingLeft ? kPickupLaneRtlY : kPickupLaneLtrY;

    glPushMatrix();
    glTranslatef(xPos, laneY, 0.0f);
    if (facingLeft) {
        glTranslatef(carLen, 0.0f, 0.0f);
        glScalef(-1.0f, 1.0f, 1.0f);
    }

    /* Underbody shadow */
    glColor3f(0.12f, 0.12f, 0.14f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0);
    glVertex2f(carLen, y0);
    glVertex2f(carLen, y0 + 0.005f);
    glVertex2f(0.0f, y0 + 0.005f);
    glEnd();

    /* Rear wheel arch */
    glColor3f(0.38f, 0.10f, 0.09f);
    glBegin(GL_QUADS);
    glVertex2f(rearAxle - wheelR * 1.15f, y0 + 0.004f);
    glVertex2f(rearAxle + wheelR * 1.20f, y0 + 0.004f);
    glVertex2f(rearAxle + wheelR * 1.05f, yBody + 0.006f);
    glVertex2f(rearAxle - wheelR * 1.00f, yBody + 0.006f);
    glEnd();

    /* Cargo bed — outer shell (silver) */
    glColor3f(0.76f, 0.78f, 0.82f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, yRail);
    glVertex2f(bedEnd, yRail);
    glVertex2f(bedEnd, bedTop);
    glVertex2f(0.0f, bedTop);
    glEnd();

    /* Bed liner (dark composite floor + walls) */
    glColor3f(0.20f, 0.21f, 0.24f);
    glBegin(GL_QUADS);
    glVertex2f(0.006f, yBody * 0.55f + y0);
    glVertex2f(bedEnd - 0.008f, yBody * 0.55f + y0);
    glVertex2f(bedEnd - 0.008f, bedTop - 0.005f);
    glVertex2f(0.006f, bedTop - 0.005f);
    glEnd();

    /* Tailgate */
    glColor3f(0.68f, 0.70f, 0.74f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, yBody * 0.62f + y0);
    glVertex2f(0.005f, yBody * 0.62f + y0);
    glVertex2f(0.005f, bedTop - 0.002f);
    glVertex2f(0.0f, bedTop - 0.002f);
    glEnd();
    glColor3f(0.14f, 0.14f, 0.16f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, yBody + bedWallH * 0.42f);
    glVertex2f(0.004f, yBody + bedWallH * 0.42f);
    glVertex2f(0.004f, yBody + bedWallH * 0.58f);
    glVertex2f(0.0f, yBody + bedWallH * 0.58f);
    glEnd();

    /* Bed rail caps (chrome) */
    glColor3f(0.78f, 0.79f, 0.83f);
    glBegin(GL_QUADS);
    glVertex2f(0.004f, bedTop - 0.003f);
    glVertex2f(bedEnd - 0.004f, bedTop - 0.003f);
    glVertex2f(bedEnd - 0.004f, bedTop);
    glVertex2f(0.004f, bedTop);
    glEnd();

    /* Cab rear / back glass surround */
    glColor3f(0.42f, 0.09f, 0.08f);
    glBegin(GL_QUADS);
    glVertex2f(bedEnd - 0.003f, yBody);
    glVertex2f(bedEnd + 0.008f, yBody);
    glVertex2f(bedEnd + 0.008f, cabTop);
    glVertex2f(bedEnd - 0.003f, cabTop);
    glEnd();

    /* Cab lower body */
    glColor3f(0.58f, 0.13f, 0.11f);
    glBegin(GL_QUADS);
    glVertex2f(bedEnd, yBody);
    glVertex2f(cabEnd, yBody);
    glVertex2f(cabEnd, cabTop - cabH * 0.18f);
    glVertex2f(bedEnd, cabTop - cabH * 0.18f);
    glEnd();

    /* Belt line highlight */
    glColor3f(0.68f, 0.18f, 0.15f);
    glBegin(GL_QUADS);
    glVertex2f(bedEnd + 0.004f, yBody + bodyH * 0.42f);
    glVertex2f(cabEnd - 0.006f, yBody + bodyH * 0.42f);
    glVertex2f(cabEnd - 0.006f, yBody + bodyH * 0.52f);
    glVertex2f(bedEnd + 0.004f, yBody + bodyH * 0.52f);
    glEnd();

    /* Hood + front fender */
    glColor3f(0.54f, 0.12f, 0.10f);
    glBegin(GL_QUADS);
    glVertex2f(cabEnd - carLen * 0.10f, yBody);
    glVertex2f(carLen, yBody);
    glVertex2f(carLen, yBody + cabH * 0.26f);
    glVertex2f(cabEnd - carLen * 0.02f, yBody + cabH * 0.12f);
    glEnd();

    /* Front wheel arch */
    glColor3f(0.48f, 0.11f, 0.09f);
    glBegin(GL_QUADS);
    glVertex2f(frontAxle - wheelR * 1.05f, y0 + 0.004f);
    glVertex2f(frontAxle + wheelR * 1.20f, y0 + 0.004f);
    glVertex2f(frontAxle + wheelR * 1.15f, yBody + 0.006f);
    glVertex2f(frontAxle - wheelR * 1.10f, yBody + 0.006f);
    glEnd();

    /* Cab roof */
    glColor3f(0.72f, 0.20f, 0.17f);
    glBegin(GL_QUADS);
    glVertex2f(bedEnd + carLen * 0.05f, cabTop - cabH * 0.10f);
    glVertex2f(cabEnd - carLen * 0.04f, cabTop - cabH * 0.10f);
    glVertex2f(cabEnd - carLen * 0.06f, cabTop);
    glVertex2f(bedEnd + carLen * 0.03f, cabTop);
    glEnd();

    /* Door window */
    glColor3f(0.52f, 0.72f, 0.90f);
    glBegin(GL_QUADS);
    glVertex2f(bedEnd + carLen * 0.07f, yBody + 0.010f);
    glVertex2f(cabEnd - carLen * 0.17f, yBody + 0.010f);
    glVertex2f(cabEnd - carLen * 0.19f, cabTop - cabH * 0.14f);
    glVertex2f(bedEnd + carLen * 0.09f, cabTop - cabH * 0.14f);
    glEnd();

    /* Windshield */
    glColor3f(0.58f, 0.78f, 0.94f);
    glBegin(GL_QUADS);
    glVertex2f(cabEnd - carLen * 0.15f, yBody + 0.008f);
    glVertex2f(cabEnd - 0.005f, yBody + 0.008f);
    glVertex2f(cabEnd - 0.008f, cabTop - cabH * 0.10f);
    glVertex2f(cabEnd - carLen * 0.17f, cabTop - cabH * 0.16f);
    glEnd();

    /* Side mirror */
    glColor3f(0.14f, 0.14f, 0.16f);
    glBegin(GL_QUADS);
    glVertex2f(cabEnd - carLen * 0.14f, cabTop - cabH * 0.22f);
    glVertex2f(cabEnd - carLen * 0.11f, cabTop - cabH * 0.22f);
    glVertex2f(cabEnd - carLen * 0.10f, cabTop - cabH * 0.12f);
    glVertex2f(cabEnd - carLen * 0.13f, cabTop - cabH * 0.12f);
    glEnd();

    /* Door handle */
    glColor3f(0.80f, 0.81f, 0.84f);
    glBegin(GL_QUADS);
    glVertex2f(bedEnd + carLen * 0.20f, yBody + bodyH * 0.62f);
    glVertex2f(bedEnd + carLen * 0.24f, yBody + bodyH * 0.62f);
    glVertex2f(bedEnd + carLen * 0.24f, yBody + bodyH * 0.68f);
    glVertex2f(bedEnd + carLen * 0.20f, yBody + bodyH * 0.68f);
    glEnd();

    /* Running board / side step */
    glColor3f(0.22f, 0.22f, 0.24f);
    glBegin(GL_QUADS);
    glVertex2f(bedEnd + carLen * 0.04f, y0 + 0.005f);
    glVertex2f(cabEnd - carLen * 0.06f, y0 + 0.005f);
    glVertex2f(cabEnd - carLen * 0.06f, y0 + 0.011f);
    glVertex2f(bedEnd + carLen * 0.04f, y0 + 0.011f);
    glEnd();

    /* Front bumper — face + top */
    glColor3f(0.70f, 0.71f, 0.75f);
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.016f, y0 + 0.005f);
    glVertex2f(carLen, y0 + 0.005f);
    glVertex2f(carLen, y0 + 0.024f);
    glVertex2f(carLen - 0.016f, y0 + 0.024f);
    glEnd();
    glColor3f(0.86f, 0.87f, 0.90f);
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.018f, y0 + 0.019f);
    glVertex2f(carLen, y0 + 0.019f);
    glVertex2f(carLen, y0 + 0.026f);
    glVertex2f(carLen - 0.018f, y0 + 0.026f);
    glEnd();

    /* Grille + lower intake */
    glColor3f(0.16f, 0.16f, 0.18f);
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.18f);
    glVertex2f(carLen, yBody + bodyH * 0.18f);
    glVertex2f(carLen, yBody + bodyH * 0.88f);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.88f);
    glEnd();
    glColor3f(0.28f, 0.28f, 0.30f);
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.30f);
    glVertex2f(carLen, yBody + bodyH * 0.30f);
    glVertex2f(carLen, yBody + bodyH * 0.38f);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.38f);
    glEnd();
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.48f);
    glVertex2f(carLen, yBody + bodyH * 0.48f);
    glVertex2f(carLen, yBody + bodyH * 0.56f);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.56f);
    glEnd();
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.66f);
    glVertex2f(carLen, yBody + bodyH * 0.66f);
    glVertex2f(carLen, yBody + bodyH * 0.74f);
    glVertex2f(carLen - 0.004f, yBody + bodyH * 0.74f);
    glEnd();

    /* Rear bumper — face + top */
    glColor3f(0.70f, 0.71f, 0.75f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0 + 0.005f);
    glVertex2f(0.016f, y0 + 0.005f);
    glVertex2f(0.016f, y0 + 0.024f);
    glVertex2f(0.0f, y0 + 0.024f);
    glEnd();
    glColor3f(0.86f, 0.87f, 0.90f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0 + 0.019f);
    glVertex2f(0.018f, y0 + 0.019f);
    glVertex2f(0.018f, y0 + 0.026f);
    glVertex2f(0.0f, y0 + 0.026f);
    glEnd();

    /* Headlights */
    glColor3f(0.98f, 0.96f, 0.72f);
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.003f, y0 + 0.013f);
    glVertex2f(carLen, y0 + 0.013f);
    glVertex2f(carLen, y0 + 0.030f);
    glVertex2f(carLen - 0.003f, y0 + 0.030f);
    glEnd();
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.003f, yBody + bodyH * 0.08f);
    glVertex2f(carLen, yBody + bodyH * 0.08f);
    glVertex2f(carLen, yBody + bodyH * 0.22f);
    glVertex2f(carLen - 0.003f, yBody + bodyH * 0.22f);
    glEnd();

    /* Taillights */
    glColor3f(0.94f, 0.12f, 0.10f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0 + 0.014f);
    glVertex2f(0.003f, y0 + 0.014f);
    glVertex2f(0.003f, y0 + 0.032f);
    glVertex2f(0.0f, y0 + 0.032f);
    glEnd();
    glColor3f(0.94f, 0.12f, 0.10f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, yBody + bedWallH * 0.35f);
    glVertex2f(0.003f, yBody + bedWallH * 0.35f);
    glVertex2f(0.003f, yBody + bedWallH * 0.62f);
    glVertex2f(0.0f, yBody + bedWallH * 0.62f);
    glEnd();

    draw_vehicle_wheels(rearAxle, frontAxle, wheelR);

    glPopMatrix();
}

void draw_private_car(GLfloat xPos, bool facingLeft)
{
    const float carLen  = 0.22f;
    const float bodyH   = 0.045f;
    const float cabinH  = 0.040f;
    const float wheelR  = 0.026f;
    const float y0      = wheelR;
    const float cabTop  = y0 + bodyH + cabinH;

    const float laneY = facingLeft ? kPrivateLaneRtlY : kPrivateLaneLtrY;

    glPushMatrix();
    glTranslatef(xPos, laneY, 0.0f);
    if (facingLeft) {
        glTranslatef(carLen, 0.0f, 0.0f);
        glScalef(-1.0f, 1.0f, 1.0f);
    }

    /* Lower body */
    glColor3f(0.08f, 0.22f, 0.55f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0);
    glVertex2f(carLen, y0);
    glVertex2f(carLen, y0 + bodyH);
    glVertex2f(0.0f, y0 + bodyH);
    glEnd();

    /* Trunk (rear) */
    glColor3f(0.10f, 0.26f, 0.60f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0 + bodyH * 0.55f);
    glVertex2f(carLen * 0.22f, y0 + bodyH * 0.55f);
    glVertex2f(carLen * 0.22f, y0 + bodyH);
    glVertex2f(0.0f, y0 + bodyH);
    glEnd();

    /* Hood */
    glColor3f(0.11f, 0.30f, 0.68f);
    glBegin(GL_QUADS);
    glVertex2f(carLen * 0.68f, y0 + bodyH);
    glVertex2f(carLen, y0 + bodyH);
    glVertex2f(carLen, y0 + bodyH + cabinH * 0.28f);
    glVertex2f(carLen * 0.74f, y0 + bodyH + cabinH * 0.12f);
    glEnd();

    /* Cabin */
    glColor3f(0.12f, 0.34f, 0.72f);
    glBegin(GL_QUADS);
    glVertex2f(carLen * 0.24f, y0 + bodyH);
    glVertex2f(carLen * 0.74f, y0 + bodyH);
    glVertex2f(carLen * 0.68f, cabTop);
    glVertex2f(carLen * 0.28f, cabTop);
    glEnd();

    /* Roof */
    glColor3f(0.14f, 0.36f, 0.76f);
    glBegin(GL_QUADS);
    glVertex2f(carLen * 0.30f, cabTop - cabinH * 0.06f);
    glVertex2f(carLen * 0.66f, cabTop - cabinH * 0.06f);
    glVertex2f(carLen * 0.62f, cabTop);
    glVertex2f(carLen * 0.34f, cabTop);
    glEnd();

    /* Front windshield */
    glColor3f(0.58f, 0.76f, 0.93f);
    glBegin(GL_QUADS);
    glVertex2f(carLen * 0.58f, y0 + bodyH + 0.008f);
    glVertex2f(carLen * 0.72f, y0 + bodyH + 0.008f);
    glVertex2f(carLen * 0.68f, cabTop - 0.008f);
    glVertex2f(carLen * 0.56f, cabTop - cabinH * 0.14f);
    glEnd();

    /* Side windows (front + rear doors) */
    glColor3f(0.55f, 0.73f, 0.90f);
    glBegin(GL_QUADS);
    glVertex2f(carLen * 0.38f, y0 + bodyH + 0.010f);
    glVertex2f(carLen * 0.52f, y0 + bodyH + 0.010f);
    glVertex2f(carLen * 0.50f, cabTop - 0.010f);
    glVertex2f(carLen * 0.36f, cabTop - 0.010f);
    glEnd();
    glBegin(GL_QUADS);
    glVertex2f(carLen * 0.30f, y0 + bodyH + 0.010f);
    glVertex2f(carLen * 0.42f, y0 + bodyH + 0.010f);
    glVertex2f(carLen * 0.40f, cabTop - 0.010f);
    glVertex2f(carLen * 0.28f, cabTop - 0.010f);
    glEnd();

    /* Door line */
    glColor3f(0.06f, 0.18f, 0.45f);
    glBegin(GL_QUADS);
    glVertex2f(carLen * 0.52f, y0 + bodyH + 0.006f);
    glVertex2f(carLen * 0.524f, y0 + bodyH + 0.006f);
    glVertex2f(carLen * 0.524f, cabTop - 0.006f);
    glVertex2f(carLen * 0.52f, cabTop - 0.006f);
    glEnd();

    /* Bumpers */
    glColor3f(0.20f, 0.20f, 0.22f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0);
    glVertex2f(carLen, y0);
    glVertex2f(carLen, y0 + 0.005f);
    glVertex2f(0.0f, y0 + 0.005f);
    glEnd();

    /* Headlights */
    glColor3f(1.0f, 1.0f, 0.55f);
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.003f, y0 + 0.011f);
    glVertex2f(carLen, y0 + 0.011f);
    glVertex2f(carLen, y0 + 0.027f);
    glVertex2f(carLen - 0.003f, y0 + 0.027f);
    glEnd();
    glBegin(GL_QUADS);
    glVertex2f(carLen - 0.003f, y0 + bodyH - 0.019f);
    glVertex2f(carLen, y0 + bodyH - 0.019f);
    glVertex2f(carLen, y0 + bodyH - 0.005f);
    glVertex2f(carLen - 0.003f, y0 + bodyH - 0.005f);
    glEnd();

    /* Taillights */
    glColor3f(0.92f, 0.10f, 0.10f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, y0 + 0.011f);
    glVertex2f(0.003f, y0 + 0.011f);
    glVertex2f(0.003f, y0 + 0.026f);
    glVertex2f(0.0f, y0 + 0.026f);
    glEnd();

    draw_vehicle_wheels(carLen * 0.26f, carLen * 0.74f, wheelR);

    glPopMatrix();
}

void draw_cars()
{
    draw_pickup_car(pickup_car_position, pickup_car_speed < 0.0f);
    draw_private_car(private_car_position, private_car_speed < 0.0f);
}

void r_l_train()
{
    glPushMatrix();
    glTranslatef(train_position, kSceneYOffset, 0.0f);
    glRotatef(180,0,1,0);
    glScalef(-1,1,0);

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.01, 0.695);
    glVertex2f(0.05, 0.695);
    glVertex2f(0.05 ,0.699);
    glVertex2f(0.01, 0.699);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.025, 0.677);
    glVertex2f(0.028, 0.677);
    glVertex2f(0.05 ,0.685);
    glVertex2f(0.045, 0.685);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.045, 0.685);
    glVertex2f(0.05, 0.685);
    glVertex2f(0.025 ,0.699);
    glVertex2f(0.023, 0.699);
    glEnd();


    //Body-1
    glBegin(GL_QUADS);
    glColor3f(0, 1, 0);
    glVertex2f(0.0, 0.67);
    glVertex2f(0.1, 0.67);
    glVertex2f(.1 ,0.677);
    glVertex2f(0, 0.677);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(1, 1, 1);
    glVertex2f(0.0, 0.63);
    glVertex2f(0.1, 0.63);
    glVertex2f(.1 ,0.67);
    glVertex2f(0, 0.67);
    glEnd();


    // Dore-1
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.01, 0.635);
    glVertex2f(0.025, 0.635);
    glVertex2f(.025 ,0.665);
    glVertex2f(0.01, 0.665);
    glEnd();

    //Windows-1
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.03, 0.64);
    glVertex2f(0.06, 0.64);
    glVertex2f(.06 ,0.665);
    glVertex2f(0.03, 0.665);
    glEnd();

    //Dore-2
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.065, 0.635);
    glVertex2f(0.08, 0.635);
    glVertex2f(.08 ,0.665);
    glVertex2f(0.065, 0.665);
    glEnd();

    //Windows-2
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.085, 0.64);
    glVertex2f(0.1, 0.64);
    glVertex2f(.1,0.665);
    glVertex2f(0.085, 0.665);
    glEnd();

    //Body-2
    glBegin(GL_QUADS);
    glColor3f(1, 1, 1);
    glVertex2f(0.105, 0.63);
    glVertex2f(0.2, 0.63);
    glVertex2f(.2 ,0.67);
    glVertex2f(0.105, 0.67);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0, 1, 0);
    glVertex2f(0.105, 0.67);
    glVertex2f(0.2, 0.67);
    glVertex2f(.2 ,0.677);
    glVertex2f(0.105, 0.677);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.11, 0.635);
    glVertex2f(0.125, 0.635);
    glVertex2f(.125 ,0.665);
    glVertex2f(0.11, 0.665);
    glEnd();

    //Windows-3
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.13, 0.64);
    glVertex2f(0.16, 0.64);
    glVertex2f(.16 ,0.665);
    glVertex2f(0.13, 0.665);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.165, 0.635);
    glVertex2f(0.18, 0.635);
    glVertex2f(.18 ,0.665);
    glVertex2f(0.165, 0.665);
    glEnd();

    //Windows-2
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.185, 0.64);
    glVertex2f(0.2, 0.64);
    glVertex2f(.2,0.665);
    glVertex2f(0.185, 0.665);
    glEnd();

    //Body-3
    glBegin(GL_QUADS);
    glColor3f(1, 1, 1);
    glVertex2f(0.205, 0.63);
    glVertex2f(0.3, 0.63);
    glVertex2f(.3 ,0.67);
    glVertex2f(0.205, 0.67);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0, 1, 0);
    glVertex2f(0.205, 0.67);
    glVertex2f(0.3, 0.67);
    glVertex2f(.3,0.677);
    glVertex2f(0.205, 0.677);
    glEnd();


    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.21, 0.635);
    glVertex2f(0.225, 0.635);
    glVertex2f(.225 ,0.665);
    glVertex2f(0.21, 0.665);
    glEnd();

    //Windows-3
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.23, 0.64);
    glVertex2f(0.26, 0.64);
    glVertex2f(.26 ,0.665);
    glVertex2f(0.23, 0.665);
    glEnd();

    //Dore-2
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.265, 0.635);
    glVertex2f(0.28, 0.635);
    glVertex2f(.28 ,0.665);
    glVertex2f(0.265, 0.665);
    glEnd();

    //Windows-2
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.285, 0.64);
    glVertex2f(0.3, 0.64);
    glVertex2f(.3,0.665);
    glVertex2f(0.285, 0.665);
    glEnd();

    //Body 4
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.37, 0.695);
    glVertex2f(0.41, 0.695);
    glVertex2f(0.41 ,0.699);
    glVertex2f(0.37, 0.699);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.389, 0.677);
    glVertex2f(0.391, 0.677);
    glVertex2f(0.41 ,0.685);
    glVertex2f(0.399, 0.685);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.40, 0.685);
    glVertex2f(0.41, 0.685);
    glVertex2f(0.391 ,0.699);
    glVertex2f(0.389, 0.699);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0, 1, 0);
    glVertex2f(0.305, 0.67);
    glVertex2f(0.41, 0.67);
    glVertex2f(.41 ,0.677);
    glVertex2f(0.305, 0.677);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(1, 1, 1);
    glVertex2f(0.305, 0.63);
    glVertex2f(0.41, 0.63);
    glVertex2f(.41,0.67);
    glVertex2f(0.305, 0.67);
    glEnd();

    /////////////////////dore3
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.31, 0.635);
    glVertex2f(0.325, 0.635);
    glVertex2f(.325 ,0.665);
    glVertex2f(0.31, 0.665);
    glEnd();

    //Windows-3
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.33, 0.64);
    glVertex2f(0.36, 0.64);
    glVertex2f(.36 ,0.665);
    glVertex2f(0.33, 0.665);
    glEnd();

    //Dore-2
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.365, 0.635);
    glVertex2f(0.38, 0.635);
    glVertex2f(.38 ,0.665);
    glVertex2f(0.365, 0.665);
    glEnd();

    //Windows-2
    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(0.385, 0.64);
    glVertex2f(0.4, 0.64);
    glVertex2f(.4,0.665);
    glVertex2f(0.385, 0.665);
    glEnd();

    glPopMatrix();
    glLoadIdentity();
}

void buildings()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    // 1st Building
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.6f, 0.6f);
    glVertex2f(0.0f, 0.50f);
    glVertex2f(0.1f, 0.50f);
    glVertex2f(0.1f, 0.80f);
    glVertex2f(0.0f, 0.80f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.5f, 0.5f);
    glVertex2f(0.1f, 0.50f);
    glVertex2f(0.15f, 0.50f);
    glVertex2f(0.15f, 0.78f);
    glVertex2f(0.1f, 0.80f);
    glEnd();

    //1st windows
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.0f, 0.5f);
    glVertex2f(0.05f, 0.5f);
    glVertex2f(0.05f, 0.60f);
    glVertex2f(0.0f, 0.60f);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.05f, 0.60f);
    glVertex2f(0.1f, 0.60f);
    glVertex2f(0.1f, 0.65f);
    glVertex2f(0.05f, 0.65f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.005f, 0.65f);
    glVertex2f(0.05f, 0.65f);
    glVertex2f(0.05f, 0.70f);
    glVertex2f(0.005f, 0.70f);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.05f, 0.70f);
    glVertex2f(0.1f, 0.70f);
    glVertex2f(0.1f, 0.75f);
    glVertex2f(0.05f, 0.75f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.005f, 0.75f);
    glVertex2f(0.05f, 0.75f);
    glVertex2f(0.05f, 0.795f);
    glVertex2f(0.005f, 0.795f);
    glEnd();


    //1st
    glBegin(GL_QUADS);
    glColor3f(0.6f, 0.0f, 0.0f);
    glVertex2f(0.35f, 0.50f);
    glVertex2f(0.65f, 0.50f);
    glVertex2f(0.65f, 0.80f);
    glVertex2f(0.35f, 0.80f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.36f, 0.50f);
    glVertex2f(0.64f, 0.50f);
    glVertex2f(0.64f, 0.54f);
    glVertex2f(0.36f, 0.54f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.36f, 0.55f);
    glVertex2f(0.64f, 0.55f);
    glVertex2f(0.64f, 0.59f);
    glVertex2f(0.36f, 0.59f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.36f, 0.60f);
    glVertex2f(0.64f, 0.60f);
    glVertex2f(0.64f, 0.64f);
    glVertex2f(0.36f, 0.64f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.36f, 0.65f);
    glVertex2f(0.64f, 0.65f);
    glVertex2f(0.64f, 0.69f);
    glVertex2f(0.36f, 0.69f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.36f, 0.70f);
    glVertex2f(0.64f, 0.70f);
    glVertex2f(0.64f, 0.74f);
    glVertex2f(0.36f, 0.74f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(0.36f, 0.75f);
    glVertex2f(0.64f, 0.75f);
    glVertex2f(0.64f, 0.79f);
    glVertex2f(0.36f, 0.79f);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.40,0.80);
    glVertex2f(0.42f, 0.50f);
    glVertex2f(0.45f, 0.50f);
    glVertex2f(0.45f, 0.79f);
    glVertex2f(0.42f, 0.79f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.00,0.40,0.80);
    glVertex2f(0.55f, 0.50f);
    glVertex2f(0.57f, 0.50f);
    glVertex2f(0.57f, 0.79f);
    glVertex2f(0.55f, 0.79f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.6f, 0.0f, 0.3f);
    glVertex2f(0.42f, 0.80f);
    glVertex2f(0.57f, 0.80f);
    glVertex2f(0.57f, 0.85f);
    glVertex2f(0.42f, 0.85f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.6f, 0.6f, 0.6f);
    glVertex2f(0.42f, 0.85f);
    glVertex2f(0.57f, 0.85f);

    glVertex2f(0.5f, 0.90f);
    glVertex2f(0.5f, 0.90f);
    glEnd();

    //1st
    glBegin(GL_QUADS);
    glColor3f(0.6f, 0.6f, 0.6f);
    glVertex2f(0.7f, 0.50f);
    glVertex2f(0.85f, 0.50f);
    glVertex2f(0.85f, 0.90f);
    glVertex2f(0.7f, 0.90f);
    glEnd();

    //windows 4
    glBegin(GL_QUADS);
    glColor3f(0.00f,0.50f,0.60f);
    glVertex2f(0.77f, 0.50f);
    glVertex2f(0.79f, 0.50f);
    glVertex2f(0.79f, 0.90f);
    glVertex2f(0.77f, 0.90f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.00,0.35,0.70);
    glVertex2f(0.7f, 0.50f);
    glVertex2f(0.85f, 0.50f);
    glVertex2f(0.85f, 0.550f);
    glVertex2f(0.7f, 0.550f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.00,0.35,0.70);
    glVertex2f(0.7f, 0.560f);
    glVertex2f(0.85f, 0.560f);
    glVertex2f(0.85f, 0.60f);
    glVertex2f(0.7f, 0.600f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.00,0.35,0.70);
    glVertex2f(0.7f, 0.620f);
    glVertex2f(0.85f, 0.620f);
    glVertex2f(0.85f, 0.670f);
    glVertex2f(0.7f, 0.67f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.00,0.35,0.70);
    glVertex2f(0.7f, 0.690f);
    glVertex2f(0.85f, 0.690f);
    glVertex2f(0.85f, 0.740f);
    glVertex2f(0.7f, 0.74f);
    glEnd();
    glBegin(GL_QUADS);
    glColor3f(0.00,0.35,0.70);
    glVertex2f(0.7f, 0.760f);
    glVertex2f(0.85f, 0.760f);
    glVertex2f(0.85f, 0.810f);
    glVertex2f(0.7f, 0.810f);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.35,0.70);
    glVertex2f(0.7f, 0.830f);
    glVertex2f(0.85f, 0.830f);
    glVertex2f(0.85f, 0.880f);
    glVertex2f(0.7f, 0.88f);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.3f, 0.3f, 0.3f);
    glVertex2f(0.85f, 0.50f);
    glVertex2f(0.9f, 0.50f);
    glVertex2f(0.9f, 0.88f);
    glVertex2f(0.85f, 0.90f);
    glEnd();

    glPopMatrix();
}
void Wire()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(-1, 0.7);
    glVertex2f(1, 0.7);
    glVertex2f(1 ,0.702);
    glVertex2f(-1, 0.702);
    glEnd();

    glPopMatrix();
}
void pillar()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    //----- P1 -----
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.97, 0.57);
    glVertex2f(-0.95 ,0.57);
    glVertex2f(-0.92 ,0.63);
    glVertex2f(-1, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.97, 0.5);
    glVertex2f(-0.95, 0.5);
    glVertex2f(-0.95 ,0.57);
    glVertex2f(-0.97, 0.57);
    glEnd();

    //---- P2 ----
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.77, 0.57);
    glVertex2f(-0.75 ,0.57);
    glVertex2f(-0.72 ,0.63);
    glVertex2f(-0.8, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.77, 0.5);
    glVertex2f(-0.75, 0.5);
    glVertex2f(-0.75 ,0.57);
    glVertex2f(-0.77, 0.57);
    glEnd();


    //---- P3 ----
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.57, 0.57);
    glVertex2f(-0.55 ,0.57);
    glVertex2f(-0.52 ,0.63);
    glVertex2f(-0.6, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.57, 0.5);
    glVertex2f(-0.55, 0.5);
    glVertex2f(-0.55 ,0.57);
    glVertex2f(-0.57, 0.57);
    glEnd();


    //---- P4 ----
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.37, 0.57);
    glVertex2f(-0.35 ,0.57);
    glVertex2f(-0.32 ,0.63);
    glVertex2f(-0.4, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.37, 0.5);
    glVertex2f(-0.35, 0.5);
    glVertex2f(-0.35 ,0.57);
    glVertex2f(-0.37, 0.57);
    glEnd();


    //---- P5 ----
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.17, 0.57);
    glVertex2f(-0.15 ,0.57);
    glVertex2f(-0.12 ,0.63);
    glVertex2f(-0.2, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-0.17, 0.5);
    glVertex2f(-0.15, 0.5);
    glVertex2f(-0.15 ,0.57);
    glVertex2f(-0.17, 0.57);
    glEnd();


    //---P6---
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(0.15 ,0.57);
    glVertex2f(0.17, 0.57);
    glVertex2f(0.2 ,0.63);
    glVertex2f(0.12, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(0.17, 0.5);
    glVertex2f(0.15, 0.5);
    glVertex2f(0.15 ,0.57);
    glVertex2f(0.17, 0.57);
    glEnd();

    //---P7---
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(0.35 ,0.57);
    glVertex2f(0.37, 0.57);
    glVertex2f(0.4 ,0.63);
    glVertex2f(0.32, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(0.37, 0.5);
    glVertex2f(0.35, 0.5);
    glVertex2f(0.35 ,0.57);
    glVertex2f(0.37, 0.57);
    glEnd();
    //---P9---
    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(0.65 ,0.57);
    glVertex2f(0.67, 0.57);
    glVertex2f(0.7 ,0.63);
    glVertex2f(0.62, 0.63);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);

    glVertex2f(0.65, 0.5);
    glVertex2f(0.67, 0.5);
    glVertex2f(0.67, 0.57);
    glVertex2f(0.65 ,0.57);

    glEnd();

    glPopMatrix();
}

void bridge()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    glBegin(GL_QUADS);
    glColor3f(0.00,0.17,0.20);
    glVertex2f(-1, 0.6);
    glVertex2f(1, 0.6);
    glVertex2f(1 ,0.63);
    glVertex2f(-1, 0.63);
    glEnd();

    glPopMatrix();
}

void bridge_wirepillar()
{
    float ww = 100;
    ///  --------   1    ----------
    ///  -------- Pillar ----------
    float L = 140.0;
    float l = 40.0;
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);
    glScalef(0.005,0.005,0);

    /// ------ 1 -------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f,260.0f-L);
    glVertex2f(62.0f,282.0f-L);
    glEnd();

    /// ------- 2 ---------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f-l,260.0f-L);
    glVertex2f(62.0f-l,282.0f-L);
    glEnd();

    ///--------- 3 ----------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f-2*l,260.0f-L);
    glVertex2f(62.0f-2*l,282.0f-L);
    glEnd();

    /// ------- 4 ----------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f-3*l,260.0f-L);
    glVertex2f(62.0f-3*l,282.0f-L);
    glEnd();

    /// ------- 5 -------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f-4*l,260.0f-L);
    glVertex2f(62.0f-4*l,282.0f-L);
    glEnd();

    /// ------ 6 --------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f-5*l,260.0f-L);
    glVertex2f(62.0f-5*l,282.0f-L);
    glEnd();

    /// -------- 7 ---------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f-6*l,260.0f-L);
    glVertex2f(62.0f-6*l,282.0f-L);
    glEnd();

    /// ------- 8 ---------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f+l,260.0f-L);
    glVertex2f(62.0f+l,282.0f-L);
    glEnd();

    /// ------ 9 -------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f+2.2*l,260.0f-L);
    glVertex2f(62.0f+2.2*l,282.0f-L);
    glEnd();

    /// ------- 10 --------
    glColor3ub(0,0,0);
    glLineWidth(6.0f);
    glBegin(GL_LINES);
    glVertex2f(62.0f+3*l,260.0f-L);
    glVertex2f(62.0f+3*l,282.0f-L);
    glEnd();

    glPopMatrix();
}
//--------------- Bench --------------
void bench_busstopage()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    glBegin(GL_QUADS);
    glColor3f(0,0,0);
    glVertex2f(-0.11, 0.52);
    glVertex2f(-0.05 ,0.52);
    glVertex2f(-0.04, 0.53);
    glVertex2f(-0.12, 0.53);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0,0,0);
    glVertex2f(-0.03, 0.52);
    glVertex2f(0.03,0.52);
    glVertex2f(0.04, 0.53);
    glVertex2f(-0.04, 0.53);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0,0,0);
    glVertex2f(0.05, 0.52);
    glVertex2f(0.11 ,0.52);
    glVertex2f(0.12, 0.53);
    glVertex2f(0.04, 0.53);
    glEnd();

    glPopMatrix();
}
void busstopage()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    glBegin(GL_QUADS);
    glColor3f(0,500,0);
    glVertex2f(0.11 ,0.50);
    glVertex2f(-0.11, 0.50);
    glVertex2f(-0.12, 0.55);
    glVertex2f(0.12, 0.55);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0.3f, 0.3f, 0.0f);
    glVertex2f(-0.12, 0.55);
    glVertex2f(0.12, 0.55);
    glVertex2f(0.11 ,0.59);
    glVertex2f(-0.11, 0.59);
    glEnd();

    glPopMatrix();
}
void road_border()
{
    glPushMatrix();
    glTranslatef(0.0f, kSceneYOffset, 0.0f);

    glBegin(GL_QUADS);
    glColor3f(0,0,0);
    glVertex2f(-1, 0.49);
    glVertex2f(1, 0.49);
    glVertex2f(1 ,0.50);
    glVertex2f(-1, 0.50);
    glEnd();

// ------------- White line -----------------
    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(-1, 0.49);
    glVertex2f(-0.98, 0.49);
    glVertex2f(-0.98 ,0.50);
    glVertex2f(-1, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(-0.9, 0.49);
    glVertex2f(-0.8, 0.49);
    glVertex2f(-0.8 ,0.50);
    glVertex2f(-0.9, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(-0.7, 0.49);
    glVertex2f(-0.6, 0.49);
    glVertex2f(-0.6 ,0.50);
    glVertex2f(-0.7, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(-0.5, 0.49);
    glVertex2f(-0.4, 0.49);
    glVertex2f(-0.4 ,0.50);
    glVertex2f(-0.5, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(-0.3, 0.49);
    glVertex2f(-0.2, 0.49);
    glVertex2f(-0.2 ,0.50);
    glVertex2f(-0.3, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(-0.1, 0.49);
    glVertex2f(-0.05, 0.49);
    glVertex2f(-0.05 ,0.50);
    glVertex2f(-0.1, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(0.0, 0.49);
    glVertex2f(0.05, 0.49);
    glVertex2f(0.05,0.50);
    glVertex2f(0.0, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(0.15, 0.49);
    glVertex2f(0.2, 0.49);
    glVertex2f(0.2 ,0.50);
    glVertex2f(0.15, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(0.35, 0.49);
    glVertex2f(0.4, 0.49);
    glVertex2f(0.4 ,0.50);
    glVertex2f(0.35, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(0.55, 0.49);
    glVertex2f(0.6, 0.49);
    glVertex2f(0.6 ,0.50);
    glVertex2f(0.55, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(0.65, 0.49);
    glVertex2f(0.7, 0.49);
    glVertex2f(0.7 ,0.50);
    glVertex2f(0.65, 0.50);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(1,1,1);
    glVertex2f(0.85, 0.49);
    glVertex2f(0.9, 0.49);
    glVertex2f(0.9 ,0.50);
    glVertex2f(0.85, 0.50);
    glEnd();

    glPopMatrix();
}

static void draw_manhole(float cx, float cy, float radius)
{
    const float innerR = radius * 0.72f;

    draw_circle(cx, cy, radius, 52, 52, 55);
    draw_circle(cx, cy, innerR, 26, 26, 28);

    glColor3f(0.16f, 0.16f, 0.18f);
    glLineWidth(1.4f);
    glBegin(GL_LINES);
    glVertex2f(cx - innerR * 0.88f, cy);
    glVertex2f(cx + innerR * 0.88f, cy);
    glVertex2f(cx, cy - innerR * 0.88f);
    glVertex2f(cx, cy + innerR * 0.88f);
    glEnd();
    glLineWidth(1.0f);
}

void road1()
{
    const float road1Bottom = 0.1f;
    const float road1Top    = kRoad1Top;
    const float road1MidY   = (road1Bottom + road1Top) * 0.5f;
    const float midLineHalfThick = 0.0055f;
    const float centerDashW = 0.072f;
    const float centerGapW  = 0.055f;
    const float centerPeriod = centerDashW + centerGapW;

    glBegin(GL_QUADS);
    glColor3f(0.2,0.2,0.2);
    glVertex2f(-1, road1Bottom);
    glVertex2f(1, road1Bottom);
    glVertex2f(1 ,road1Top);
    glVertex2f(-1, road1Top);
    glEnd();

    glColor3f(0.90f, 1.0f, 0.3f);
    for (float cx = -1.0f; cx < 1.0f; cx += centerPeriod) {
        float x1 = cx;
        float x2 = cx + centerDashW;
        if (x2 > 1.0f) {
            x2 = 1.0f;
        }
        if (x2 > x1) {
            glBegin(GL_QUADS);
            glVertex2f(x1, road1MidY - midLineHalfThick);
            glVertex2f(x2, road1MidY - midLineHalfThick);
            glVertex2f(x2, road1MidY + midLineHalfThick);
            glVertex2f(x1, road1MidY + midLineHalfThick);
            glEnd();
        }
    }

    /* Manholes on upper road (5 total) */
    draw_manhole(-0.78f, road1MidY - 0.009f, 0.019f);
    draw_manhole(-0.38f, road1MidY - 0.011f, 0.021f);
    draw_manhole( 0.02f, road1MidY - 0.010f, 0.020f);
    draw_manhole( 0.44f, road1MidY - 0.008f, 0.022f);
    draw_manhole( 0.82f, road1MidY - 0.009f, 0.019f);
}

void public_bus()
{
    glPushMatrix();
    glTranslatef(bus_position, kSceneYOffset, 0.0f);

    //---------------- Body ----------------
    glBegin(GL_QUADS);
    glColor3f(1, 0, 0);
    glVertex2f(-.9, 0.47);
    glVertex2f(-0.67, 0.47);
    glVertex2f(-.67,0.55);
    glVertex2f(-0.9, 0.55);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(-.89, 0.49);
    glVertex2f(-0.695, 0.49);
    glVertex2f(-.695 ,0.53);
    glVertex2f(-0.89, 0.53);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(-.69, 0.48);
    glVertex2f(-0.67, 0.48);
    glVertex2f(-.67,0.53);
    glVertex2f(-0.69, 0.53);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(-0.68, 0.545);
    glVertex2f(-.65, 0.545);
    glVertex2f(-.65,0.55);
    glVertex2f(-0.68, 0.55);
    glEnd();

    glBegin(GL_QUADS);
    glColor3f(0, 0, 0);
    glVertex2f(-0.658, 0.52);
    glVertex2f(-.65, 0.52);
    glVertex2f(-.65,0.55);
    glVertex2f(-0.658, 0.55);
    glEnd();

    draw_circle(-0.87,0.47,0.015,1,1,1);
    draw_circle(-0.83,0.47,0.015,1,1,1);
    draw_circle(-0.71,0.47,0.015,1,1,1);

    glPopMatrix();
    glLoadIdentity();
}

void roadtoriver()
{
    const float road1Bottom = 0.05f;
    const float road1Top    =  0.1f;


    glBegin(GL_QUADS);
    glColor3f(0.5f, 0.8f, 0.5f);
    glVertex2f(-1, road1Bottom);
    glVertex2f(1, road1Bottom);
    glVertex2f(1 ,road1Top);
    glVertex2f(-1, road1Top);
    glEnd();
}


void river()
{
    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.6f, 0.8f);
    glVertex2f(-1.0f, river_bottom_y);
    glVertex2f(1.0f, river_bottom_y);
    glVertex2f(1.0f, river_top_y);
    glVertex2f(-1.0f, river_top_y);
    glEnd();
}

static void draw_river_flood_top_overlay(void)
{
    if (river_top_y <= kRiverTopNormalY + 0.0005f) {
        return;
    }

    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.52f, 0.74f);
    glVertex2f(-1.0f, kRiverTopNormalY);
    glVertex2f(1.0f, kRiverTopNormalY);
    glVertex2f(1.0f, river_top_y);
    glVertex2f(-1.0f, river_top_y);
    glEnd();
}

static void draw_river_flood_bottom_overlay(void)
{
    if (river_bottom_y >= kRiverBottomNormalY - 0.0005f) {
        return;
    }

    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.54f, 0.76f);
    glVertex2f(-1.0f, river_bottom_y);
    glVertex2f(1.0f, river_bottom_y);
    glVertex2f(1.0f, kRiverBottomNormalY);
    glVertex2f(-1.0f, kRiverBottomNormalY);
    glEnd();
}

static void update_river_flood_level(void)
{
    if (kCloudSeasons[cloud_season].hasRain) {
        river_top_y += kRiverRiseRate;
        if (river_top_y > kRiverTopMaxY) {
            river_top_y = kRiverTopMaxY;
        }
        river_bottom_y -= kRiverRiseRate;
        if (river_bottom_y < kRiverBottomMinY) {
            river_bottom_y = kRiverBottomMinY;
        }
    } else {
        if (river_top_y > kRiverTopNormalY) {
            river_top_y -= kRiverDrainRate;
            if (river_top_y < kRiverTopNormalY) {
                river_top_y = kRiverTopNormalY;
            }
        }
        if (river_bottom_y < kRiverBottomNormalY) {
            river_bottom_y += kRiverDrainRate;
            if (river_bottom_y > kRiverBottomNormalY) {
                river_bottom_y = kRiverBottomNormalY;
            }
        }
    }
}


static bool boat_exited_screen(float pos, float speed)
{
    if (speed > 0.0f) {
        return pos > kBoatExitRight;
    }
    return pos < kBoatExitLeft;
}

static void respawn_top_boat_random(void)
{
    const float mag = speedboat_speed * (0.88f + (rand() % 5) * 0.04f);

    if (rand() % 2 == 0) {
        /* Right to left */
        boat_speed[kTopBoatIndex] = -mag;
        boat_position[kTopBoatIndex] = kBoatSpawnRight + (rand() % 12) * 0.04f;
    } else {
        /* Left to right */
        boat_speed[kTopBoatIndex] = mag;
        boat_position[kTopBoatIndex] = kBoatSpawnLeft - (rand() % 12) * 0.04f;
    }
}

static void respawn_boat(int index)
{
    if (index == kTopBoatIndex) {
        respawn_top_boat_random();
        return;
    }

    const float sign = (boat_speed[index] < 0.0f) ? -1.0f : 1.0f;
    const float mag = speedboat_speed * (0.88f + (rand() % 5) * 0.04f);

    if (sign < 0.0f) {
        boat_position[index] = kBoatSpawnRight + (rand() % 12) * 0.04f;
    } else {
        boat_position[index] = kBoatSpawnLeft - (rand() % 12) * 0.04f;
    }
    boat_speed[index] = sign * mag;
}

static void draw_boat_wake(GLfloat sternX, float laneY, bool movingLeft, bool boatMoving)
{
    if (!boatMoving) {
        return;
    }

    const float wakeLen = 0.11f + 0.018f * sinf(wave_offset * 3.2f);
    const float wakeSpread = 0.022f;
    const float ySurf = laneY - 0.006f;

    glColor3f(0.72f, 0.94f, 0.98f);
    glBegin(GL_TRIANGLES);
    if (movingLeft) {
        glVertex2f(sternX, ySurf);
        glVertex2f(sternX + wakeLen, ySurf + wakeSpread);
        glVertex2f(sternX + wakeLen, ySurf - wakeSpread);
    } else {
        glVertex2f(sternX, ySurf);
        glVertex2f(sternX - wakeLen, ySurf + wakeSpread);
        glVertex2f(sternX - wakeLen, ySurf - wakeSpread);
    }
    glEnd();
}

static void draw_speedboat(GLfloat xPos, bool flipForRightTravel, float laneY,
                           float stripeR, float stripeG, float stripeB, bool boatMoving)
{
    const float boatLen  = 0.28f;
    const float hullH    = 0.040f;
    const float deckH    = 0.016f;
    const float cabinH   = 0.030f;
    const float draft    = 0.010f;

    const float yKeel    = -draft;
    const float yWater   = 0.0f;
    const float yDeck    = hullH * 0.52f;
    const float yGunwale = hullH * 0.88f;
    const float yCabinTop = yGunwale + deckH + cabinH;

    glPushMatrix();
    glTranslatef(xPos, laneY, 0.0f);
    if (flipForRightTravel) {
        glTranslatef(boatLen, 0.0f, 0.0f);
        glScalef(-1.0f, 1.0f, 1.0f);
    }

    /* Lower hull (navy) */
    glColor3f(0.05f, 0.12f, 0.42f);
    glBegin(GL_QUADS);
    glVertex2f(0.028f, yKeel);
    glVertex2f(boatLen - 0.034f, yKeel);
    glVertex2f(boatLen - 0.020f, yWater);
    glVertex2f(0.012f, yWater);
    glEnd();

    /* Main hull (white) */
    glColor3f(0.96f, 0.97f, 0.99f);
    glBegin(GL_QUADS);
    glVertex2f(0.0f, yWater);
    glVertex2f(boatLen - 0.028f, yWater);
    glVertex2f(boatLen - 0.018f, yGunwale);
    glVertex2f(0.018f, yGunwale);
    glEnd();

    /* Bow cap (pointed nose) */
    glBegin(GL_TRIANGLES);
    glVertex2f(0.0f, yWater + 0.004f);
    glVertex2f(0.0f, yGunwale - 0.006f);
    glVertex2f(0.034f, yDeck);
    glEnd();

    /* Deck surface */
    glColor3f(0.90f, 0.91f, 0.93f);
    glBegin(GL_QUADS);
    glVertex2f(0.040f, yDeck);
    glVertex2f(boatLen * 0.72f, yDeck);
    glVertex2f(boatLen * 0.70f, yGunwale - 0.004f);
    glVertex2f(0.044f, yGunwale - 0.004f);
    glEnd();

    /* Racing stripe */
    glColor3f(stripeR, stripeG, stripeB);
    glBegin(GL_QUADS);
    glVertex2f(0.050f, yWater + hullH * 0.22f);
    glVertex2f(boatLen * 0.62f, yWater + hullH * 0.22f);
    glVertex2f(boatLen * 0.62f, yWater + hullH * 0.34f);
    glVertex2f(0.050f, yWater + hullH * 0.34f);
    glEnd();

    /* Cockpit floor */
    glColor3f(0.22f, 0.24f, 0.28f);
    glBegin(GL_QUADS);
    glVertex2f(boatLen * 0.30f, yDeck);
    glVertex2f(boatLen * 0.66f, yDeck);
    glVertex2f(boatLen * 0.64f, yGunwale);
    glVertex2f(boatLen * 0.32f, yGunwale);
    glEnd();

    /* Cabin roof (behind glass — does not cover windshield area) */
    glColor3f(0.92f, 0.93f, 0.95f);
    glBegin(GL_QUADS);
    glVertex2f(boatLen * 0.48f, yCabinTop - cabinH * 0.08f);
    glVertex2f(boatLen * 0.64f, yCabinTop - cabinH * 0.08f);
    glVertex2f(boatLen * 0.62f, yCabinTop);
    glVertex2f(boatLen * 0.50f, yCabinTop);
    glEnd();

    /* Side window (on top of roof edge) */
    glColor3f(0.40f, 0.72f, 0.82f);
    glBegin(GL_QUADS);
    glVertex2f(boatLen * 0.36f, yGunwale + 0.006f);
    glVertex2f(boatLen * 0.48f, yGunwale + 0.006f);
    glVertex2f(boatLen * 0.46f, yCabinTop - cabinH * 0.12f);
    glVertex2f(boatLen * 0.34f, yCabinTop - cabinH * 0.12f);
    glEnd();

    /* Windshield (drawn after roof so it stays visible) */
    glColor3f(0.45f, 0.78f, 0.86f);
    glBegin(GL_QUADS);
    glVertex2f(boatLen * 0.52f, yGunwale + 0.004f);
    glVertex2f(boatLen * 0.66f, yGunwale + 0.004f);
    glVertex2f(boatLen * 0.62f, yCabinTop - cabinH * 0.10f);
    glVertex2f(boatLen * 0.50f, yCabinTop - cabinH * 0.18f);
    glEnd();

    /* Windshield frame */
    glColor3f(0.08f, 0.14f, 0.38f);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2f(boatLen * 0.52f, yGunwale);
    glVertex2f(boatLen * 0.50f, yCabinTop - cabinH * 0.14f);
    glVertex2f(boatLen * 0.66f, yGunwale);
    glVertex2f(boatLen * 0.62f, yCabinTop - cabinH * 0.08f);
    glEnd();
    glLineWidth(1.0f);

    /* Transom (stern wall) */
    glColor3f(0.88f, 0.89f, 0.91f);
    glBegin(GL_QUADS);
    glVertex2f(boatLen - 0.026f, yWater);
    glVertex2f(boatLen, yWater);
    glVertex2f(boatLen, yGunwale);
    glVertex2f(boatLen - 0.026f, yGunwale);
    glEnd();

    /* Outboard motor */
    glColor3f(0.18f, 0.20f, 0.24f);
    glBegin(GL_QUADS);
    glVertex2f(boatLen + 0.002f, yWater + 0.006f);
    glVertex2f(boatLen + 0.022f, yWater + 0.006f);
    glVertex2f(boatLen + 0.022f, yGunwale - 0.010f);
    glVertex2f(boatLen + 0.002f, yGunwale - 0.010f);
    glEnd();

    /* Motor cowling accent */
    glColor3f(0.28f, 0.30f, 0.34f);
    glBegin(GL_QUADS);
    glVertex2f(boatLen + 0.004f, yGunwale - 0.028f);
    glVertex2f(boatLen + 0.020f, yGunwale - 0.028f);
    glVertex2f(boatLen + 0.020f, yGunwale - 0.012f);
    glVertex2f(boatLen + 0.004f, yGunwale - 0.012f);
    glEnd();

    /* Propeller hub */
    glColor3f(0.55f, 0.56f, 0.58f);
    draw_circle(boatLen + 0.026f, yWater + 0.012f, 0.007f, 140, 142, 145);

    /* Rub rail */
    glColor3f(0.10f, 0.16f, 0.36f);
    glBegin(GL_QUADS);
    glVertex2f(0.022f, yGunwale - 0.003f);
    glVertex2f(boatLen - 0.020f, yGunwale - 0.003f);
    glVertex2f(boatLen - 0.020f, yGunwale);
    glVertex2f(0.022f, yGunwale);
    glEnd();

    glPopMatrix();

    const float sternWorldX = flipForRightTravel ? xPos : xPos + boatLen;
    draw_boat_wake(sternWorldX, laneY, !flipForRightTravel, boatMoving);
}

void speed_boat()
{
    static const float kStripe[kBoatCount][3] = {
        {0.82f, 0.10f, 0.12f},
        {0.10f, 0.48f, 0.22f},
        {0.12f, 0.28f, 0.78f},
        {0.78f, 0.52f, 0.08f},
        {0.62f, 0.18f, 0.72f}
    };
    int drawOrder[kBoatCount];
    int i, j;

    for (i = 0; i < kBoatCount; i++) {
        drawOrder[i] = i;
    }
    /* Draw higher river lanes first, lower lanes last (lower boats on top). */
    for (i = 0; i < kBoatCount - 1; i++) {
        for (j = i + 1; j < kBoatCount; j++) {
            if (kBoatLaneForBoat[drawOrder[j]] > kBoatLaneForBoat[drawOrder[i]]) {
                const int tmp = drawOrder[i];
                drawOrder[i] = drawOrder[j];
                drawOrder[j] = tmp;
            }
        }
    }

    for (i = 0; i < kBoatCount; i++) {
        const int b = drawOrder[i];
        const bool movingRight = boat_speed[b] > 0.0f;
        const float laneY = kBoatLaneForBoat[b];
        draw_speedboat(boat_position[b], movingRight, laneY,
                       kStripe[b][0], kStripe[b][1], kStripe[b][2],
                       boat_is_active(b));
    }
}

void riverside_grass()
{
    /* Grass shoulder below river; road asphalt top -0.64. */
    const float grassBottom = kTurbineGrassBottom;
    const float grassTop    = kTurbineGrassTop;

    glBegin(GL_QUADS);
    glColor3f(0.38f, 0.72f, 0.32f);
    glVertex2f(-1.0f, grassBottom);
    glVertex2f(1.0f, grassBottom);
    glVertex2f(1.0f, grassTop);
    glVertex2f(-1.0f, grassTop);
    glEnd();
}

static void draw_turbine_blade(float length, float width)
{
    glBegin(GL_QUADS);
    glVertex2f(0.0f, -width);
    glVertex2f(length, -width * 0.35f);
    glVertex2f(length, width * 0.35f);
    glVertex2f(0.0f, width);
    glEnd();
}

void draw_wind_turbine(void)
{
    const float baseY    = kTurbineGrassBottom;
    const float hubY     = kTurbineY;
    const float poleW    = 0.011f;
    const float bladeLen = 0.10f;
    const float bladeW   = 0.013f;
    int i;

    glColor3f(0.72f, 0.74f, 0.76f);
    glBegin(GL_QUADS);
    glVertex2f(kTurbineX - poleW, baseY);
    glVertex2f(kTurbineX + poleW, baseY);
    glVertex2f(kTurbineX + poleW, hubY);
    glVertex2f(kTurbineX - poleW, hubY);
    glEnd();

    glColor3f(0.86f, 0.87f, 0.89f);
    glBegin(GL_QUADS);
    glVertex2f(kTurbineX - 0.026f, hubY - 0.007f);
    glVertex2f(kTurbineX + 0.026f, hubY - 0.007f);
    glVertex2f(kTurbineX + 0.026f, hubY + 0.012f);
    glVertex2f(kTurbineX - 0.026f, hubY + 0.012f);
    glEnd();

    glColor3f(0.42f, 0.44f, 0.46f);
    draw_circle(kTurbineX, hubY, 0.009f, 68, 70, 73);

    glColor3f(0.94f, 0.95f, 0.97f);
    glPushMatrix();
    glTranslatef(kTurbineX, hubY, 0.0f);
    glRotatef(turbine_blade_angle, 0.0f, 0.0f, 1.0f);
    for (i = 0; i < 3; i++) {
        glPushMatrix();
        glRotatef((float)i * 120.0f, 0.0f, 0.0f, 1.0f);
        draw_turbine_blade(bladeLen, bladeW);
        glPopMatrix();
    }
    glPopMatrix();
}

void road()
{
    const float asphaltTop = -0.64f;
    const float curbTop    = -0.59f;
    const float roadMidY   = (asphaltTop + -1.0f) * 0.5f;
    const float midLineHalfThick = 0.0055f;
    const float centerDashW = 0.072f;
    const float centerGapW  = 0.055f;
    const float centerPeriod = centerDashW + centerGapW;

    glBegin(GL_QUADS);
    glColor3f(0.2f, 0.2f, 0.2f);
    glVertex2f(-1.0f, -1.0f);
    glVertex2f(1.0f, -1.0f);
    glVertex2f(1.0f, asphaltTop);
    glVertex2f(-1.0f, asphaltTop);
    glEnd();

    /* Dashed yellow center line on middle of asphalt */
    glColor3f(0.90f, 1.0f, 0.3f);
    for (float cx = -1.0f; cx < 1.0f; cx += centerPeriod) {
        float x1 = cx;
        float x2 = cx + centerDashW;
        if (x2 > 1.0f) {
            x2 = 1.0f;
        }
        if (x2 > x1) {
            glBegin(GL_QUADS);
            glVertex2f(x1, roadMidY - midLineHalfThick);
            glVertex2f(x2, roadMidY - midLineHalfThick);
            glVertex2f(x2, roadMidY + midLineHalfThick);
            glVertex2f(x1, roadMidY + midLineHalfThick);
            glEnd();
        }
    }

    glBegin(GL_QUADS);
    glColor3f(0.0f, 0.0f, 0.0f);
    glVertex2f(-1.0f, asphaltTop);
    glVertex2f(1.0f, asphaltTop);
    glVertex2f(1.0f, curbTop);
    glVertex2f(-1.0f, curbTop);
    glEnd();
}

void warehouse()
{
    /* Sits on roadtoriver grass (0.05–0.10); base at strip top. */
    const float baseY = 0.05f;

    /// ------------Top------------
    glBegin(GL_TRIANGLES);
    glColor3ub(155,155,255);
    glVertex2f(0.75f, baseY + 0.20f);
    glColor3ub(55,55,255);
    glVertex2f(0.93f, baseY + 0.30f);
    glVertex2f(1.15f, baseY + 0.20f);
    glEnd();
    /// -----------Body-------------
    glBegin(GL_QUADS);
    glColor3ub(55,55,55);
    glVertex2f(0.75f, baseY);
    glColor3ub(204,204,204);
    glVertex2f(0.75f, baseY + 0.20f);
    glVertex2f(1.0f, baseY + 0.20f);
    glVertex2f(1.0f, baseY);
    glEnd();
    /// -----------Door-------------
    glBegin(GL_QUADS);
    glColor3ub(0,0,0);
    glVertex2f(0.8f, baseY);
    glVertex2f(0.8f, baseY + 0.17f);
    glVertex2f(1.0f, baseY + 0.17f);
    glVertex2f(1.0f, baseY);
    glEnd();
}

void update_car(int value)
{
    if (!cars_rng_ready) {
        srand((unsigned)time(NULL));
        respawn_car_random(&pickup_car_position, &pickup_car_speed);
        respawn_car_random(&private_car_position, &private_car_speed);
        cars_rng_ready = true;
    }

    pickup_car_position += pickup_car_speed;
    private_car_position += private_car_speed;

    if (car_exited_screen(pickup_car_position, pickup_car_speed)) {
        respawn_car_random(&pickup_car_position, &pickup_car_speed);
    }
    if (car_exited_screen(private_car_position, private_car_speed)) {
        respawn_car_random(&private_car_position, &private_car_speed);
    }

    glutPostRedisplay();
    glutTimerFunc(30, update_car, 0);
}

void update_train(int value)
{
    if (is_train_moving) {
        train_position += train_speed;
        if (train_position > 2.5) {
            train_position = -1.5f;
        }
    }
    glutPostRedisplay();
    glutTimerFunc(30, update_train, 0);
}

void update_bus(int value) {
    if (is_bus_moving) {
        bus_position += bus_speed;
        if (bus_position > 2.0) {
            bus_position = -1.5f;
        }
    }
    glutPostRedisplay();
    glutTimerFunc(30, update_bus, 0);
}

void update_clouds(int value) {
    cloud_position += cloud_speed;
    if (cloud_position > 2.5) {
        cloud_position = -1.8f;
    }
    glutPostRedisplay();
    glutTimerFunc(30, update_clouds, 0);
}

void update_waves(int value) {
    wave_offset += wave_speed;
    if (kCloudSeasons[cloud_season].hasRain) {
        rain_offset += 0.045f;
        if (rain_offset > 20.0f) {
            rain_offset = 0.0f;
        }
    }
    update_river_flood_level();
    glutPostRedisplay();
    glutTimerFunc(30, update_waves, 0);
}

static void adjust_all_boat_speeds(float deltaMag)
{
    for (int i = 0; i < kBoatCount; i++) {
        const float sign = (boat_speed[i] < 0.0f) ? -1.0f : 1.0f;
        float mag = fabsf(boat_speed[i]) + deltaMag;
        if (mag < 0.002f) {
            mag = 0.002f;
        }
        boat_speed[i] = sign * mag;
    }
}

void update_speed_boat(int value)
{
    if (!boats_rng_ready) {
        srand((unsigned)time(NULL) + 17);
        respawn_top_boat_random();
        boats_rng_ready = true;
    }

    for (int i = 0; i < kBoatCount; i++) {
        if (!boat_is_active(i)) {
            continue;
        }
        boat_position[i] += boat_speed[i];
        if (boat_exited_screen(boat_position[i], boat_speed[i])) {
            respawn_boat(i);
        }
    }
    glutPostRedisplay();
    glutTimerFunc(8, update_speed_boat, 0);
}

void update_turbine(int value)
{
    if (is_turbine_rotating) {
        turbine_blade_angle += turbine_rotation_speed;
        if (turbine_blade_angle >= 360.0f) {
            turbine_blade_angle -= 360.0f;
        }
    }
    glutPostRedisplay();
    glutTimerFunc(30, update_turbine, 0);
}

void mouse_input(int button, int state, int x, int y)
{
    (void)x;
    (void)y;
    if (state != GLUT_DOWN) {
        return;
    }
    if (button == GLUT_LEFT_BUTTON) {
        is_turbine_rotating = false;
    } else if (button == GLUT_RIGHT_BUTTON) {
        is_turbine_rotating = true;
    }
}


// --- Main Functions ---

void reshape(GLsizei width, GLsizei height)
{
    if(height == 0) height = 1;

    GLfloat aspect_ratio = (GLfloat)width / (GLfloat)height;
    scene_aspect = aspect_ratio;
    glViewport(0,0,width,height);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    if(width >= height)
        gluOrtho2D(-1.0 * aspect_ratio, 1.0 * aspect_ratio, -1.0, 1.0);
    else
        gluOrtho2D(-1.0, 1.0, -1.0 / aspect_ratio, 1.0 / aspect_ratio);
}

void keyboard_input(unsigned char key, int x, int y) {
    switch (key) {
        case 's':  // ----- Stop the bus ------
            is_bus_moving = false;
            break;
        case 'r': // ------ Run the bus -------
            is_bus_moving = true;
            break;
        case 'o': // ------- Stop boats 0–3 ------
            is_boat_moving = false;
            break;
        case 'p': // ------ Run boats 0–3 -------
            is_boat_moving = true;
            break;
        case 'b': // ------ Start top-lane boat (random direction) --
            respawn_top_boat_random();
            is_top_boat_moving = true;
            break;
        case 'e': // ------ End top-lane boat; next start is random --
            is_top_boat_moving = false;
            respawn_top_boat_random();
            break;
        case 'u': // ------ Speed up boat -------
            speedboat_speed += 0.0015f;
            adjust_all_boat_speeds(0.0015f);
            break;
        case 'd': // ----- Speed down boat ------
            if (speedboat_speed > 0.002f) {
                speedboat_speed -= 0.0015f;
                adjust_all_boat_speeds(-0.0015f);
            }
            break;
        case 'i': // ----- Speed up cars (pickup + private, like boat 'u') --
            car_base_speed += 0.0015f;
            adjust_all_car_speeds(0.0015f);
            break;
        case 'k': // ----- Speed down cars (like boat 'd') ---------------
            if (car_base_speed > 0.002f) {
                car_base_speed -= 0.0015f;
                adjust_all_car_speeds(-0.0015f);
            }
            break;
        case 'f': // ----- Speed up bus (like boat 'u') ----
            adjust_bus_speed(kBusSpeedStep);
            break;
        case 'g': // ----- Speed down bus (like boat 'd') --
            adjust_bus_speed(-kBusSpeedStep);
            break;
        case 't': // ----- Speed up train / rail ---------
            adjust_train_speed(kTrainSpeedStep);
            break;
        case 'h': // ----- Speed down train / rail -------
            adjust_train_speed(-kTrainSpeedStep);
            break;
        case 'j': // ------ Run / start train ----------
            is_train_moving = true;
            break;
        case 'l': // ------ Stop train -----------------
            is_train_moving = false;
            break;
        case 'c': // ------ Cycle cloud season ---------
            next_cloud_season();
            break;
    }
   // glutPostRedisplay();
}

void console_log()
{
    cout << "For Start Bus press 'r' and for Stop Bus press 's' " << endl;
    cout << "Bus speed up 'f', speed down 'g'" << endl;
    cout << "For Start Boats press 'p' and for Stop Boats press 'o' " << endl;
    cout << "For Start Top-lane Boat press 'b' and for Stop Top-lane Boat press 'e' " << endl;
    cout << "For Speed Up Boat press 'u' and for Speed Down Boat press 'd' " << endl;
    cout << "Cars (pickup + private): speed up 'i', speed down 'k' " << endl;
    cout << "Train: start 'j', stop 'l' " << endl;
    cout << "Train speed up 't', speed down 'h' " << endl;
    cout << "Cloud season: press 'c' to cycle (Summer -> Night -> Winter -> Rain) " << endl;
    cout << "Starting cloud season: " << kCloudSeasons[cloud_season].name << endl;
    cout << "Wind turbine: left mouse = stop rotation, right mouse = start rotation" << endl;
}

// ------------ Main display function --------------
void Display()
{
    glClear(GL_COLOR_BUFFER_BIT);

    sky();
    draw_night_stars();
    draw_sun();
    draw_clouds();
    buildings();
    aiub_d();
    r_l_train();
    Wire();
    bridge_wirepillar();
    bridge();
    road_border();
    pillar();

    road1();
    busstopage();
    bench_busstopage();

    river();
    roadtoriver();
    draw_river_flood_top_overlay();


    riverside_grass();
    draw_river_flood_bottom_overlay();
    draw_wind_turbine();
    road();
    draw_night_overlay();
    draw_lampposts_all_roads();

    public_bus();
    draw_cars();
    draw_night_vehicle_headlights();
    lamppost_lights_all_roads();

    warehouse();
    speed_boat();


    draw_rain();

    glFlush();
}

void initGL()
{
    glClearColor(1.0, 1.0, 1.0, 1.0);
    glShadeModel(GL_SMOOTH);
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitWindowSize(980, 980);
    glutInitWindowPosition(0, 0);
    glutInitDisplayMode(GLUT_SINGLE | GLUT_RGB);
    console_log();

    glutCreateWindow("Urban City");
    glutDisplayFunc(Display);
    glutReshapeFunc(reshape);

    glutKeyboardFunc(keyboard_input);
    glutMouseFunc(mouse_input);

    glutTimerFunc(10, update_speed_boat, 0);
    glutTimerFunc(30, update_turbine, 0);
    glutTimerFunc(30, update_car, 0);
    glutTimerFunc(30, update_train, 0);
    glutTimerFunc(30, update_bus, 0);
    glutTimerFunc(30, update_clouds, 0);
    glutTimerFunc(30, update_waves, 0);

    apply_cloud_season(0);
    initGL();
    glutMainLoop();

    return 0;
}

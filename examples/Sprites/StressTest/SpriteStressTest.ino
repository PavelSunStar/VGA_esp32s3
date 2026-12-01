#include "VGA_esp32.h"
#include "Sprite.h"
#include "Matrix.h"
#include "small_padlle.h"
#include <math.h>

VGA_esp32 vga;
Sprite sp(vga);

#define WIDTH       320
#define HEIGHT      240
#define NUM_SPRITES 330
#define NUM_STARS   180

const uint16_t mask = 0b00011100;

struct Object {
    float x, y;
    float vx, vy;
    float ang, va;
    float zoom, phase;
    uint8_t frame;
};

struct Star {
    int x, y;
    uint8_t speed;
    uint8_t color;
};

Object obj[NUM_SPRITES];
Star stars[NUM_STARS];

uint32_t frame = 0;
uint32_t timer = 0;
uint32_t frames = 0;
uint32_t renderTime = 0;
uint32_t maxTime = 0;

int fps = 0;

float rnd(float a, float b){
    return a + (b - a) * random(10000) * 0.0001f;
}

void initObjects(){
    for (int i = 0; i < NUM_SPRITES; i++){
        Object &o = obj[i];

        o.x = random(WIDTH);
        o.y = random(HEIGHT);
        o.vx = rnd(-2.0f, 2.0f);
        o.vy = rnd(-2.0f, 2.0f);
        o.ang = random(360);
        o.va = rnd(-4.0f, 4.0f);
        o.zoom = rnd(0.5f, 1.2f);
        o.phase = rnd(0, 6.283185f);
        o.frame = random(4);
    }
}

void initStars(){
    const uint8_t colors[] = {
        0b00100101,
        0b10010010,
        0b11111111
    };

    for (int i = 0; i < NUM_STARS; i++){
        Star &s = stars[i];

        s.x = random(WIDTH);
        s.y = random(HEIGHT);
        s.speed = random(1, 4);
        s.color = colors[s.speed - 1];
    }
}

void drawStars(){
    for (int i = 0; i < NUM_STARS; i++){
        Star &s = stars[i];

        vga.putPixel(s.x, s.y, s.color);

        s.x -= s.speed;
        if (s.x < 0){
            s.x = WIDTH - 1;
            s.y = random(HEIGHT);
        }
    }
}

void drawObjects(){
    for (int i = 0; i < NUM_SPRITES; i++){
        Object &o = obj[i];

        o.x += o.vx;
        o.y += o.vy;

        if (o.x < 0){
            o.x = 0;
            o.vx = -o.vx;
        }

        if (o.x >= WIDTH){
            o.x = WIDTH - 1;
            o.vx = -o.vx;
        }

        if (o.y < 0){
            o.y = 0;
            o.vy = -o.vy;
        }

        if (o.y >= HEIGHT){
            o.y = HEIGHT - 1;
            o.vy = -o.vy; 
        }

        o.ang += o.va;
        if (o.ang >= 360) o.ang -= 360;
        if (o.ang < 0) o.ang += 360;

        o.phase += 0.035f;
        if (o.phase >= 6.283185f) o.phase -= 6.283185f;

        float z = o.zoom + sinf(o.phase) * 0.25f;
        uint8_t f = (o.frame + (frame >> 3)) & 3;

        Affine2D m = Matrix::make(
            o.x, o.y, 18, 6,
            angle(o.ang), z, z
        );

        sp.putAffineSprite(m, mask, f);
    }
}

void setup(){
    Serial.begin(115200);
    delay(500);

    vga.init(Mode320x240, ColorDepth::BPP_8, false, true);
    sp.loadSprites(_small_padlle);

    randomSeed(micros());

    initObjects();
    initStars();

    vga.cls();
    timer = millis();
}

void loop(){
    uint32_t start = micros();

    vga.cls();

    drawStars();
    drawObjects();

    uint32_t dt = micros() - start;

    renderTime += dt;
    if (dt > maxTime) maxTime = dt;

    frame++;
    frames++;

    vga.swap();

    uint32_t now = millis();

    if (now - timer >= 1000){
        fps = frames * 1000 / (now - timer);

        Serial.printf("FPS: %d | Sprites: %d\n",
                      fps, NUM_SPRITES);

        Serial.printf("Render: %lu us | Max: %lu us\n",
                      renderTime / frames, maxTime);

        Serial.println("--------------------------");

        frames = 0;
        renderTime = 0;
        maxTime = 0;
        timer = now;
    }
}
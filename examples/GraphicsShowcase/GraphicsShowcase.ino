#include <VGA_esp32.h>
#include <math.h>

VGA_esp32 vga;
const int W=320,H=240;
const uint8_t WHITE=1, RED=2, GREEN=3, BLUE=4, CYAN=5, YELLOW=6, ORANGE=7, DARK=8, GRAY=9, PINK=10;
uint32_t startTime, lastFrame, reportTime, frames=0, totalUs=0;
float fps=0, renderMs=0;
int oldScene=-1;
const char* names[]={"ARCADE INTRO","GEOMETRY ENGINE","RETRO LANDSCAPE","PALETTE ENGINE","DIGITAL DASHBOARD","FIRE & WIND","FONT ENGINE"};

uint16_t rgb(int r,int g,int b){return ((r&248)<<8)|((g&252)<<3)|(b>>3);}
void palette(){
    vga.setPalette(0,0,0,0);
    vga.setPalette(WHITE,255,255,255);
    vga.setPalette(RED,255,45,20);
    vga.setPalette(GREEN,40,255,90);
    vga.setPalette(BLUE,30,80,255);
    vga.setPalette(CYAN,30,240,255);
    vga.setPalette(YELLOW,255,245,70);
    vga.setPalette(ORANGE,255,130,20);
    vga.setPalette(DARK,12,22,45);
    vga.setPalette(GRAY,110,130,155);
    vga.setPalette(PINK,255,40,150);
    vga.paletteGradient(16,47,rgb(5,15,45),rgb(40,100,150));
    vga.paletteGradient(48,79,rgb(0,35,100),rgb(100,255,255));
    vga.paletteGradient(80,111,rgb(100,0,0),rgb(255,255,100));
    vga.paletteGradient(112,143,rgb(10,45,25),rgb(90,180,65));
    vga.paletteGradient(144,175,rgb(25,0,90),rgb(255,60,180));
    vga.paletteGradient(176,207,rgb(0,0,0),rgb(255,255,255));
    for(int i=0;i<32;i++){
        float a=i*6.2831853f/32;
        vga.setPalette(208+i, uint8_t(127+127*sinf(a)),uint8_t(127+127*sinf(a+2.0944f)),uint8_t(127+127*sinf(a+4.1888f)));
    }
    vga.paletteSave();
}
void text(int x,int y,const char* s,uint8_t c,int size=1){
    vga.resetTextEffects(); vga.setTextSize(size); vga.setTextColor(c); vga.setCursor(x,y); vga.print(s);
}
void center(int y,const char* s,uint8_t c,int size=1){
    vga.setTextSize(size); vga.setTextColor(c); vga.setCursor((W-vga.textWidth(s))/2,y); vga.print(s);
}
void stars(uint32_t f){
    for(int i=0;i<85;i++){
        int x=(i*73+19)%W,y=(i*47+13)%180;
        vga.putPixel(x,y,176+((i*7+(f>>3))&31));
    }
}
void intro(uint32_t f){
    stars(f);
    vga.setTextDepth(4,RED); vga.setTextShadow(2,2,DARK);
    center(25,"VGA ESP32",YELLOW,3);
    vga.resetTextEffects(); vga.setTextGlow(1,BLUE); center(76,"ARCADE ENGINE",CYAN,2);
    vga.resetTextEffects();
    vga.putAffineString(160,130,"GRAPHICS",GREEN,12*sinf(f*0.035f),2,2);
    vga.setTextOutline(1,RED); center(164,"SHOWCASE",WHITE,2);
    vga.resetTextEffects(); vga.setTextBlink(4); center(194,"PRESS START",YELLOW);
    vga.resetTextEffects();
}
void geometry(uint32_t f){
    for(int i=0;i<8;i++) vga.line(160,110,i*45,25,16+i*3);
    vga.rect(8,28,76,82,WHITE); vga.fillRect(15,35,69,75,BLUE);
    vga.roundRect(86,28,154,82,9,CYAN); vga.fillRoundRect(93,35,147,75,7,DARK);
    vga.triangle(170,80,200,30,230,80,YELLOW); vga.fillTriangle(240,80,272,30,304,80,ORANGE);
    vga.circle(42,120,28,CYAN); vga.fillCircle(42,120,21,BLUE);
    vga.ellipse(120,120,33,23,WHITE); vga.fillEllipse(120,120,26,16,GREEN);
    vga.arc(200,120,28,0,270,YELLOW); vga.fillPie(200,120,22,0,120,ORANGE);
    vga.pie(275,120,28,0,240,PINK);
    vga.polygon(42,181,28,6,f%360,CYAN); vga.fillPolygon(120,181,28,5,f%360,GREEN);
    vga.star(200,181,28,5,f%360,YELLOW); vga.fillStar(275,181,28,5,f%360,RED);
    vga.hLineLen(8,213,70,WHITE); vga.vLineLen(85,158,55,GRAY);
    vga.thickLine(92,214,150,214,3,CYAN);
}
void landscape(uint32_t f){
    for(int y=0;y<180;y++) vga.hLine(0,y,319,16+y*31/180);
    stars(f); vga.fillCircle(265,45,19,YELLOW);
    for(int i=0;i<4;i++) vga.fillTriangle(i*100-55,178,i*100+10,65+(i%2)*25,i*100+85,178,28+i*3);
    for(int i=0;i<8;i++) vga.fillTriangle(i*48-20,180,i*48+4,115+(i%3)*12,i*48+35,180,DARK);
    for(int i=0;i<16;i++){
        int x=i*21; vga.fillRect(x+7,166,x+9,181,ORANGE); vga.fillTriangle(x,172,x+8,139+(i%3)*5,x+16,172,112+i%16);
    }
    vga.fillRect(32,112,101,181,GRAY); vga.fillRect(29,108,104,113,GREEN);
    for(int y=114;y<182;y++) for(int x=49;x<83;x++) vga.putPixel(x,y,48+((x+y*2-f*2)&31));
    vga.fillRect(226,144,291,181,ORANGE); vga.fillTriangle(216,144,258,117,302,144,RED);
    vga.fillRect(234,151,245,163,YELLOW); vga.fillRect(274,151,285,163,YELLOW); vga.fillRect(252,159,265,181,DARK);
    vga.fillRect(0,182,319,239,52);
    for(int i=0;i<140;i++){
        int x=(i*71+f*(1+i%3))%W,y=183+(i*37)%57;
        vga.hLineLen(x,y,3+i%9,48+((i+f/3)&31));
    }
}
void paletteScene(uint32_t f){
    for(int y=24;y<208;y++){
        int base=y<70?208:y<116?48:y<162?80:176;
        for(int x=0;x<W;x+=4) vga.hLineLen(x,y,4,base+((x/10+y/12)&31));
    }
    vga.paletteRotate(208,239,1); vga.paletteRotate(48,79,1); vga.paletteRotate(80,111,-1);
    vga.paletteFade(160+int(95*(0.5f+0.5f*sinf(f*0.04f))),176,207);
    text(8,211,"COLOR CYCLING / FADE",WHITE);
}
void gauge(int x,int y,int r,float a,uint8_t c){
    vga.fillCircle(x,y,r,DARK); vga.circle(x,y,r,GRAY);
    for(int i=0;i<=10;i++){
        float t=(135+i*27)*0.017453293f;
        vga.line(x+cosf(t)*(r-3),y+sinf(t)*(r-3),x+cosf(t)*(r-9),y+sinf(t)*(r-9),WHITE);
    }
    float t=(135+a*270)*0.017453293f;
    vga.thickLine(x,y,x+cosf(t)*(r-13),y+sinf(t)*(r-13),3,c); vga.fillCircle(x,y,4,WHITE);
}
void dashboard(uint32_t f){
    float a=0.5f+0.5f*sinf(f*0.025f),b=0.5f+0.5f*sinf(f*0.017f+1);
    gauge(78,100,57,a,RED); gauge(242,100,57,b,CYAN);
    text(54,116,"SPEED",WHITE); text(218,116,"RPM",WHITE);
    vga.putPrintf(50,165,GREEN,"%03d KM/H",int(a*240));
    vga.putPrintf(210,165,CYAN,"%04d",int(b*9000));
    vga.roundRect(25,190,295,210,4,GRAY); vga.fillRect(29,194,29+int(a*260),206,GREEN);
}
void fire(uint32_t f){
    // Start from a clean frame: blur is demonstrated, not persistent feedback.
    for(int i=0;i<65;i++){
        int x=45+(i*37)%230,y=190-(i*19+f*3)%125;
        vga.fillCircle(x,y,2+i%8,80+((i+f)&31));
    }
    vga.blurWind(0,25,W,185,1,-1,8,2);
    vga.blur();
    text(64,192,"FIRE / WIND",YELLOW,2);
}
void fonts(uint32_t f){
    vga.loadFont(Font::Default8x8); text(8,28,"DEFAULT 8x8  ABC 012345",WHITE);
    vga.loadFont(Font::Arcade8x8); text(8,44,"ARCADE 8x8   ABC 012345",CYAN);
    vga.loadFont(Font::Arcade8x10); text(8,60,"ARCADE 8x10  ABC 012345",GREEN);
    vga.setTextBold(1); center(80,"BOLD TEXT",WHITE,2); vga.resetTextEffects();
    vga.setTextItalic(3); center(105,"ITALIC TEXT",GREEN,2); vga.resetTextEffects();
    vga.setTextSpacing(2); vga.setTextDepth(3,RED); center(130,"GAME OVER",ORANGE,2); vga.resetTextEffects();
    vga.setTextGradient(YELLOW,RED); center(158,"GRADIENT",YELLOW,2); vga.resetTextEffects();
    vga.setTextSize(1); vga.putAffinePrintf(160,194,CYAN,8*sinf(f*0.03f),1,1,"FRAME %lu",(unsigned long)f);
}
void setup(){
    Serial.begin(115200);
    if(!vga.init(Mode320x240,ColorDepth::BPP_8,true,true)){Serial.println("VGA init failed");while(true) delay(100);}
    palette(); vga.loadFont(Font::Arcade8x10); vga.cls(0); vga.swap();
    startTime=millis(); reportTime=micros(); lastFrame=vga.Frame();
}
void loop(){
    uint32_t f=vga.Frame();
    if(f==lastFrame){delay(1);return;} lastFrame=f;
    int scene=((millis()-startTime)/10000)%7;
    if(scene!=oldScene){vga.paletteReset();oldScene=scene;}
    uint32_t t=micros();
    vga.resetTextEffects(); vga.setTextSize(1); vga.cls(0);
    switch(scene){case 0:intro(f);break;case 1:geometry(f);break;case 2:landscape(f);break;case 3:paletteScene(f);break;case 4:dashboard(f);break;case 5:fire(f);break;case 6:fonts(f);break;}
    vga.resetTextEffects(); vga.setTextSize(1);
    vga.fillRect(0,0,319,13,0); vga.putString(4,2,names[scene],WHITE);
    vga.fillRect(0,225,319,239,0); vga.putPrintf(4,227,GREEN,"FPS %.1f  R %.2f ms  %d/7",fps,renderMs,scene+1);
    totalUs+=micros()-t; frames++;
    vga.swap();
    uint32_t dt=micros()-reportTime;
    if(dt>=1000000){fps=frames*1000000.0f/dt;renderMs=totalUs/(1000.0f*frames);Serial.printf("%s | FPS %.2f | Render %.3f ms\n",names[scene],fps,renderMs);frames=0;totalUs=0;reportTime=micros();}
}

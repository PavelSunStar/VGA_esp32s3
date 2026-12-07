#include <VGA_esp32.h>
#include <math.h>
#include <Sprite.h>
#include <TileMap.h>

VGA_esp32 vga;
const int W=320,H=240;
const uint8_t WHITE=1, RED=2, GREEN=3, BLUE=4, CYAN=5, YELLOW=6, ORANGE=7, DARK=8, GRAY=9, PINK=10;
uint32_t startTime, lastFrame, reportTime, frames=0, totalUs=0;
float fps=0, renderMs=0;
int oldScene=-1;
const char* names[]={"SPRITE STORM","PARALLAX WORLD","SPACE SHOOTER","COPPER EFFECTS","FINAL CREDITS"};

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
Sprite sp(vga);
TileMap back(vga,sp), mid(vga,sp), front(vga,sp);
const int MW=64,MH=15,N=24,STRIDE=260,HEADER=2+N*4;
const uint8_t MASK=255;
uint8_t data[HEADER+N*STRIDE], maps[3][MW*MH];
float swapMs=0; uint32_t swapUs=0, maxUs=0, sceneStart=0;
void makeAssets(){
    data[0]=8; data[1]=N-1;
    for(int i=0;i<N;i++){
        uint32_t off=i*STRIDE;
        for(int j=0;j<4;j++) data[2+i*4+j]=off>>(8*j);
        uint8_t* p=data+HEADER+off;
        p[0]=16;p[1]=0;p[2]=16;p[3]=0;p+=4;
        for(int y=0;y<16;y++) for(int x=0;x<16;x++){
            int dx=x-7,dy=y-7,d=dx*dx+dy*dy; uint8_t c=MASK;
            if(i==1) c=18;
            if(i==2) c=((x*7+y*13)%97==0)?WHITE:18;
            if(i==3 && y>=15-2*min(x,15-x)) c=29;
            if(i==4) c=29;
            if(i==5 && y>=15-2*min(x,15-x)) c=125;
            if(i==6) c=112+((x+y)&3);
            if(i>=8 && i<16) c=48+((x+2*y+(i-8)*4)&31);
            if(i>=16 && i<20 && d<49) c=80+((i-16)*5+max(0,20-d)%12);
            if(i==20 && abs(dx)<=y/2 && y<14) c=(abs(dx)<2)?WHITE:CYAN;
            if(i==21 && d<45 && ((x+y)%5!=0 || d<25)) c=176+((x*3+y*5)&15);
            if(i==22 && abs(dx)<=1 && abs(dy)<=5) c=YELLOW;
            if(i==23 && d<49 && d>12) c=144+((x+y)&15);
            p[y*16+x]=c;
        }
    }
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){
        int k=y*MW+x;
        maps[0][k]=(x+y)%3?1:2;
        maps[1][k]=y==8+(x/5)%3?3:(y>8+(x/5)%3?4:0);
        maps[2][k]=y==10+(x/7)%2?5:(y>=13?8:(y==12?6:0));
    }
}
void storm(uint32_t f,uint32_t age){
    stars(f); int n=64<<min(3,int(age/3000));
    for(int i=0;i<n;i++){
        int x=(i*73+f*(1+i%4))%336-8;
        int y=(i*47+f*(1+i%3))%210+8;
        sp.putSprite(x,y,MASK,16+((i+(f>>2))&3));
    }
    vga.putPrintf(8,207,WHITE,"SPRITES %d",n);
}
void world(uint32_t f){
    int cx=(f%8192)*2;
    back.draw(cx>>3,0);mid.draw(cx>>1,0,true,MASK);front.draw(cx,0,true,MASK);
    sp.putSprite(152,165,MASK,20);
}
void shooter(uint32_t f){
    for(int i=0;i<100;i++) vga.putPixel((i*73)%W,(i*47+f*(1+i%3))%H,176+i%32);
    int px=152+int(100*sinf(f*0.035f));
    sp.putSprite(px,190,MASK,20);
    for(int i=0;i<24;i++){
        int x=(i*79+19)%304,y=(i*53+f*(1+i%3))%210;
        sp.putSprite(x,y,MASK,21);
        if((i+f/8)%7==0) sp.putSprite(x,y,MASK,16+((f>>2)&3));
    }
    for(int i=0;i<8;i++) sp.putSprite(px,185-((f*5+i*25)%170),MASK,22);
    vga.putPrintf(8,207,YELLOW,"SCORE %06lu",(unsigned long)(f*10));
}
void copper(uint32_t f){
    for(int y=14;y<225;y++) vga.hLine(0,y,319,16+(y&31));
    for(int i=0;i<9;i++){
        int y=110+int(75*sinf(f*0.025f+i*0.55f));
        for(int j=0;j<12;j++) vga.hLine(0,y+j,319,208+((i*3+j)&31));
    }
    vga.paletteRotate(208,239,1);
    vga.setTextDepth(3,DARK);center(95,"COPPER",WHITE,3);vga.resetTextEffects();
}
void credits(uint32_t f,uint32_t age){
    for(int i=0;i<100;i++) vga.putPixel((i*73)%W,(i*47+f*(1+i%3))%H,176+i%32);
    const char* lines[]={"VGA ESP32","ARCADE ENGINE","SPRITE ENGINE","ANIMATED TILEMAP","PALETTE ENGINE","ESP32-S3","THANKS FOR WATCHING"};
    for(int i=0;i<7;i++){
        int y=210+i*36-int(age/35);
        if(y>=16 && y<210) center(y,lines[i],i%2?CYAN:YELLOW,i==0?2:1);
    }
}
void setup(){
    Serial.begin(115200);
    if(!vga.init(Mode320x240,ColorDepth::BPP_8,true,true)){Serial.println("VGA init failed");while(true) delay(100);}
    palette();vga.loadFont(Font::Arcade8x10);makeAssets();
    if(!sp.loadSprites(data)){Serial.println("Sprite load failed");while(true) delay(100);}
    sp.prepareMask(MASK);
    if(!back.begin(maps[0],MW,MH)||!mid.begin(maps[1],MW,MH)||!front.begin(maps[2],MW,MH)||!front.addAnimation(8,8,2)){Serial.println("TileMap init failed");while(true) delay(100);}
    back.setWrap(true,false);mid.setWrap(true,false);front.setWrap(true,false);
    vga.cls(0);vga.swap();startTime=millis();reportTime=micros();
}
void loop(){
    uint32_t elapsed=millis()-startTime,age=elapsed%16000;
    int scene=(elapsed/16000)%5;
    if(scene!=oldScene){vga.paletteReset();oldScene=scene;frames=totalUs=swapUs=maxUs=0;reportTime=micros();fps=renderMs=swapMs=0;}
    uint32_t f=vga.Frame(),t=micros();
    vga.resetTextEffects();vga.setTextSize(1);vga.cls(0);
    switch(scene){case 0:storm(f,age);break;case 1:world(f);break;case 2:shooter(f);break;case 3:copper(f);break;case 4:credits(f,age);break;}
    vga.resetTextEffects();vga.setTextSize(1);
    vga.fillRect(0,0,319,13,0);vga.putString(4,2,names[scene],WHITE);
    vga.fillRect(0,225,319,239,0);vga.putPrintf(4,227,GREEN,"FPS %.1f R %.2f S %.2f",fps,renderMs,swapMs);
    uint32_t r=micros()-t;totalUs+=r;if(r>maxUs)maxUs=r;
    t=micros();vga.swap();swapUs+=micros()-t;frames++;
    uint32_t now=micros(),dt=now-reportTime;
    if(dt>=1000000){fps=frames*1000000.0f/dt;renderMs=totalUs/(1000.0f*frames);swapMs=swapUs/(1000.0f*frames);
        Serial.printf("%s | N %d | FPS %.2f | R %.3f | S %.3f | MAX %.3f ms\n",names[scene],scene==0?64<<min(3,int(age/3000)):0,fps,renderMs,swapMs,maxUs/1000.0f);
        frames=totalUs=swapUs=maxUs=0;reportTime=now;}
}

#include "game.h"
#include "atmosphere.h"
#include "states.h"
#include "weapons.h"
#include <ace/managers/key.h>
#include <ace/managers/game.h>
#include <ace/managers/system.h>
#include <ace/managers/viewport/simplebuffer.h>
#include <ace/managers/viewport/tilebuffer.h>
#include <ace/managers/blit.h> // Blitting fns
#include <ace/managers/state.h>
#include <ace/managers/rand.h>
#include <ace/managers/sprite.h>
#include <ace/managers/mouse.h>
#include <ace/managers/bob.h>
#include <ace/utils/file.h>
#include <ace/utils/font.h>
#include <ace/utils/string.h>
#include <ace/utils/palette.h>
#include <mini_std/stdio.h>

#define false 0
#define true 1

//Defines Setup for the game, including the playfield size, camera margins, and other constants.
#define ATMOSPHERE_DEBUG 0
#define AIRSHIP_DEBUG 0
#define PLAYFIELD_HEIGHT (256-32) //32 for the top viewport height
#define PLAYFIELD_WIDTH 320
#define CAMERA_MARGIN_X 140       // Tunable follow behavior - how close to the edge before camera engages
#define CAMERA_MARGIN_Y 30
#define FRAME_SEC 20
#define CURSOR_SPRITE_CHANNEL 5
#define GAME_MAX_X_VEL F16(20)
#define GAME_MAX_Y_VEL F16(20)
#define TILE_SIZE_PX (1 << 4)     // matches TAG_TILEBUFFER_TILE_SHIFT
#define PX_PER_M 10               //Sets the scale of how many pixels per m
#define PROJ_W 16
#define PROJ_H 8

//put these here instead of the header since it's doing stupid shit with multi calls and thinks it's being decleared in multiple files
//cannot be larger than 15 chars due to buffer restriction
char *weapon_names[] = {
    "cannon",
    "machine gun",
};

char *projectile_names[] = {
    "cannon HE",
    "cannon AP",
    "MG FMJ"
};

//Viewports and Tile manager
static tView *s_pView; // View containing all the viewports
static tVPort *s_pVpScore; // Viewport for score
static tSimpleBufferManager *s_pScoreBuffer;
static tVPort *s_pVpMain; // Viewport for playfield
static tTileBufferManager *s_pMainBuffer;
static tRandManager *s_pRandManager;

// artwork
static tBitMap *s_pBmTestMask;
static tBitMap *s_pBmShipTest;
static tBitMap *s_pBmShipTest_Mask;
static tBitMap *s_pTiles;
static tBitMap *s_pBmCannon_Proj;
static tBitMap *s_pBmCannon_Proj_Mask;

//UI Display, Font, Text etc
tFont *fallfontsmall; //global for font
tTextBitMap *UIThrottleXBitmap;//global for throttle information
tTextBitMap *UIThrottleYBitmap;
tTextBitMap *UIVelocityXBitmap;
tTextBitMap *UIVelocityYBitmap;
tTextBitMap *UIPositionXBitmap;
tTextBitMap *UIPositionYBitmap;
tTextBitMap *UIWeaponDisplayBitmap;
tTextBitMap *UIAmmoTypeDisplayBitmap;
tTextBitMap *UIAmmoCountDisplayBitmap;
tTextBitMap *UITotalAmmoDisplayBitmap;

char displaybufferX[20];
char displaybufferY[20];
char ammobuffer[20];
tCameraManager *pCamera;

//bobs
tBob shipBob;
tBob cannonProjBob;
tBob s_sBobProjectiles[MAX_PROJECTILES]; //array holding all projectiles visual values, must be kept in sync with logical

static tBitMap *pBmMouseCursorSrc;
static tBitMap *pBmMouseCursorData;
static tSprite *pSMouseCursor;

static UBYTE *s_pProjFrameAddr[PROJ_FRAMES];
static UBYTE *s_pProjMaskAddr[PROJ_FRAMES];

short mouseX = 0;
short mouseY = 0;
short projectile_count = 0;

//game vars
UWORD ypos = 0;
UWORD xpos = 0;
UWORD pXpos = 0; //screen pos for the projectiles
UWORD pYpos = 0;

BYTE increase_throttle_y = false;
BYTE increase_throttle_x = false;
short throttle_y = 0;
short throttle_x = 0;
fix16_t g_maxPosY;
fix16_t g_maxPosX;
fix16_t g_maxPosX_m;
fix16_t g_maxPosY_m;

ULONG startTime = 0;
ULONG frame_delay = 0;
ULONG last_frame = 0;
fix16_t testdt = 0;

airship_obj airship;  //this is just a testing version, in a full version of the game i'd have these named correctly with ship types etc...
engine_obj engine;
weapon_def cannon;
weapon_def machineGun;
projectile_def cannonProj_HE;
projectile_def cannonProj_AP;
projectile_def machineGun_FMJ;
projectile_inst projectiles[MAX_PROJECTILES]; // array holding all the projectiles logical values
Atmosphere atmosphere;
Constants constants;

void gameGsCreate(void) {
  //tRayPos sRayPos = getRayPos();

  //s_pRandManager = randCreate(1+(sRayPos.bfPosY << 8), 1 + sRayPos.bfPosX);

  s_pView = viewCreate(0,TAG_VIEW_USES_AGA, 1,TAG_END); // Important thing here, you can set different palettes for the different viewports.

  //The order of the viewport creation is important, the height starts from the 0 line, then the next viewport is created below it, and so on. So the order of creation is important.
  s_pVpMain = vPortCreate(0,
  TAG_VPORT_VIEW, s_pView,
  TAG_VPORT_USES_AGA,1,
  TAG_VPORT_BPP, 5,
  TAG_VPORT_HEIGHT, PLAYFIELD_HEIGHT, //playfield height put here since I want to leave space for the score in the view
  TAG_END);

  //Viewport for score bar, now turned into the game UI at the bottom
  s_pVpScore = vPortCreate(0,
  TAG_VPORT_VIEW, s_pView,
  TAG_VPORT_BPP, 5,
  TAG_VPORT_HEIGHT, 32, //Set the height to be 32 px high
  TAG_END);

  s_pTiles = bitmapCreateFromPath("data/tilestest2.bm", 0);
  
  s_pMainBuffer = tileBufferCreate(0,
  TAG_TILEBUFFER_VPORT, s_pVpMain,
  TAG_TILEBUFFER_BITMAP_FLAGS, BMF_CLEAR | BMF_INTERLEAVED,
  TAG_TILEBUFFER_BOUND_TILE_X, WIDTH, //map size in tiles, 84x16 is 1328px
  TAG_TILEBUFFER_BOUND_TILE_Y, HEIGHT, //map size in tiles, 84x16 is 1200px
  TAG_TILEBUFFER_IS_DBLBUF, 1, //double buffering
  TAG_TILEBUFFER_TILE_SHIFT, 4, //size of the tile in bitshift, 4 for 16px tiles, 5 for 32px tiles, etc
  TAG_TILEBUFFER_REDRAW_QUEUE_LENGTH, 100, //cursor between handling fast scrolling and redrawing tiles
  TAG_TILEBUFFER_TILESET, s_pTiles,
  TAG_END);

  s_pScoreBuffer = simpleBufferCreate(0,
  TAG_SIMPLEBUFFER_VPORT, s_pVpScore,
  TAG_SIMPLEBUFFER_BITMAP_FLAGS, BMF_CLEAR,
  TAG_END);

  //For a global palette you need to load the palette into the first viewport.
  paletteLoadFromPath("data/menupal.plt", s_pVpMain->pPalette, 32); 
  drawBackgroundTiles(tile_data); //build background tiles from the tile_data array in tilemap_array.c

  //create the camera manager and set the position to the starting position of the ship.
  pCamera = s_pMainBuffer->pCamera;
  pCamera->uPos.uwX = xpos;
  pCamera->uPos.uwY = ypos;

  fallfontsmall = fontCreateFromPath("data/airshipFont.fnt");//create font

  //Build Fixed UI
  tTextBitMap *UIThrottleXStatic = fontCreateTextBitMapFromStr(fallfontsmall, "TX ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIThrottleXStatic, 0,10, 30, FONT_COOKIE);

  tTextBitMap *UIThrottleYStatic = fontCreateTextBitMapFromStr(fallfontsmall, "TY ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIThrottleYStatic, 0,20, 30, FONT_COOKIE);
  
  tTextBitMap *UIVelocityXStatic = fontCreateTextBitMapFromStr(fallfontsmall, "VX ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIVelocityXStatic, 35,10, 30, FONT_COOKIE);

  tTextBitMap *UIVelocityYStatic = fontCreateTextBitMapFromStr(fallfontsmall, "VY ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIVelocityYStatic, 35,20, 30, FONT_COOKIE);

  tTextBitMap *UIPositionXStatic = fontCreateTextBitMapFromStr(fallfontsmall, "PX ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIPositionXStatic, 80,10, 30, FONT_COOKIE);  

  tTextBitMap *UIPositionYStatic = fontCreateTextBitMapFromStr(fallfontsmall, "PY ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIPositionYStatic, 80,20, 30, FONT_COOKIE);

  tTextBitMap *UIWeaponDisplayStatic = fontCreateTextBitMapFromStr(fallfontsmall,"WEP ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIWeaponDisplayStatic, 130,10, 30, FONT_COOKIE);

  tTextBitMap *UIAmmoTypeDisplayStatic = fontCreateTextBitMapFromStr(fallfontsmall,"PROJ ");
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIAmmoTypeDisplayStatic, 130,20, 30, FONT_COOKIE);

  // tTextBitMap *UIAmmoTotalDisplayStatic = fontCreateTextBitMapFromStr(fallfontsmall,"CURR ");
  // fontDrawTextBitMap(s_pScoreBuffer->pBack, UIAmmoTotalDisplayStatic, 225,10,30,FONT_COOKIE);

  // tTextBitMap *UIAmmoMagDisplayStatic = fontCreateTextBitMapFromStr(fallfontsmall, "REM ");
  // fontDrawTextBitMap(s_pScoreBuffer->pBack,UIAmmoMagDisplayStatic, 225,20,30, FONT_COOKIE);

  // tTextBitMap *UICurrentAmmoStatic = fontCreateTextBitMapFromStr(fallfontsmall, "MAG ");
  // fontDrawTextBitMap(s_pScoreBuffer->pBack, UICurrentAmmoStatic, 250,10,30,FONT_COOKIE);

  // tTextBitMap *UITotalAmmoStatic = fontCreateTextBitMapFromStr(fallfontsmall, "Tot: ");
  // fontDrawTextBitMap(s_pScoreBuffer->pBack, UITotalAmmoStatic, 250,20,30,FONT_COOKIE);

  //create the atmosphere
  constants = constants_init(); //setup the constants
  create_atmosphere(&atmosphere,&constants); //create the three parameters with the sealevel constants

  #if ATMOSPHERE_DEBUG
    logWrite("LOG Temp1: %d\n", fix16_to_int(atmosphere.temperature));
    logWrite("LOG Pressure1: %d\n", fix16_to_int(atmosphere.pressure));
    logWrite("LOG Density1: %d\n", fix16_to_int(atmosphere.denisty));
  #endif

  //create the airship *this is to be moved to an seperate function later.
  // Ship classes, have premade functions for them.
  airship.pos = createVector2D(px_to_m(F16(PLAYFIELD_WIDTH / 2)), F16(0));
  airship.bw = 16;
  airship.bh = 14;
  airship.length = F16(23.25);
  airship.diameter = F16(3.05);
  airship.volume = calculate_volume(airship.length,airship.diameter);
  airship.dryMass = 203;
  airship.engines = 4;
  airship.cd = F16(0.029);
  airship.frontal_area = calculate_frontal_area(airship.diameter);
  airship.lateral_area = calculate_lateral_area(airship.length,airship.diameter);
  airship.xvel_max = F16(10.0);
  airship.yvel_max = F16(10.0);
  airship.weapon_count = 1;
  airship.team = 0; //player team
  airship.active_weapon = 0; //set the active weapon to the first weapon in the array

  //create the engine
  engine.mass = 2;
  engine.fuel_flow = F16(0.719);
  engine.prop_diameter = F16(2.032);
  engine.prop_efficiency = F16(0.83);
  engine.thrust = F16(0);
  engine.ve = F16(3.5);
  engine.prop_area = cal_prop_area(&engine);
  engine.thrust = F16(0); //initial value for thrust, it's calculated each frame along with everything else.

  //create the weapon (just one for now)
  cannon.mass = 8;
  cannon.type = 0;
  cannon.muzzle_vel = F16(20);
  cannon.mag_size = 40;
  cannon.fire_interval = 5;
  cannon.reload_time = 100; //in frames so 100 frames is 2sec
  
  machineGun.mass = 3;
  machineGun.type = 1;
  machineGun.muzzle_vel = F16(30);
  machineGun.mag_size = 100;
  machineGun.fire_interval = 3;
  machineGun.reload_time = 50;

  //airship weapons setup
  airship.weapons[0].def = &cannon; //need to have a check between the weapon and the projectile to make sure they are compatible.
  airship.weapons[0].health = 100;
  airship.weapons[0].total_ammo = 160;
  airship.weapons[0].cooldown_time = 0;
  airship.weapons[0].current_mag_count = cannon.mag_size;
  airship.weapons[0].reload_timer = 0;
  airship.weapons[0].reloading = 0;
  airship.weapons[0].projectile = &cannonProj_HE;

  airship.weapons[1].def = &machineGun; //need to have a check between the weapon and the projectile to make sure they are compatible.
  airship.weapons[1].health = 100;
  airship.weapons[1].total_ammo = 500;
  airship.weapons[1].cooldown_time = 0;
  airship.weapons[1].current_mag_count = machineGun.mag_size;
  airship.weapons[1].reload_timer = 0;
  airship.weapons[1].reloading = 0;
  airship.weapons[1].projectile = &machineGun_FMJ;
  
  //projectiles defs
  cannonProj_HE.mass = 200;
  cannonProj_HE.damage = 15;
  cannonProj_HE.ttl = 100; //frames at 50fps
  cannonProj_HE.bob_index = 0;
  cannonProj_HE.name = 0;
  cannonProj_HE.type = 0;

  cannonProj_AP.mass = 200;
  cannonProj_AP.damage = 20;
  cannonProj_AP.ttl = 100;
  cannonProj_AP.bob_index = 1;
  cannonProj_AP.name = 1;
  cannonProj_AP.type = 0;

  machineGun_FMJ.mass = 5;
  machineGun_FMJ.damage = 2;
  machineGun_FMJ.ttl = 100;
  machineGun_FMJ.bob_index = 2;
  machineGun_FMJ.name = 2;
  machineGun_FMJ.type = 1;

  //constant — this reuses ACE's own (already-correct) camera bounds:
  //These might be updated later to be fixed values if I standardise a mapsize.
  UWORD uwWorldPixelWidth  = pCamera->uMaxPos.uwX + s_pVpMain->uwWidth; 
  UWORD uwWorldPixelHeight = pCamera->uMaxPos.uwY + s_pVpMain->uwHeight;
  
  //set the max position for the camera to follow the ship.
  g_maxPosX = fix16_from_int(uwWorldPixelWidth - airship.bw);
  g_maxPosY = fix16_from_int(uwWorldPixelHeight);
  g_maxPosX_m = fix16_div(g_maxPosX, fix16_from_int(PX_PER_M));
  g_maxPosY_m = fix16_div(g_maxPosY, fix16_from_int(PX_PER_M));
  
  logWrite("LOG MaxPosY: %d\n", fix16_to_int(g_maxPosY));
  logWrite("LOG MaxPosX: %d\n", fix16_to_int(g_maxPosX));

  #if AIRSHIP_DEBUG
  logWrite("LOG Airship Volume: %d\n",fix16_to_int(airship.volume));
  logWrite("LOG Airship frontal: %d\n",fix16_to_int(airship.frontal_area));
  logWrite("LOG Airship lateral: %d\n",fix16_to_int(airship.lateral_area));
  #endif

  //bitmap masks for keep background under the bitmap
  s_pBmTestMask  = bitmapCreate(airship.bw,airship.bh,5,0); //explictyly using 16 
  
  //Bitmap rect test for double buffering to try fix flickering issues
  s_pBmShipTest = bitmapCreateFromPath("data/testrect.bm",0);
  s_pBmShipTest_Mask = bitmapCreateFromPath("data/testrect_mask.bm",0);

  //projectile bitmap and mask
  s_pBmCannon_Proj = bitmapCreateFromPath("data/proj_sheet.bm",0);
  s_pBmCannon_Proj_Mask = bitmapCreateFromPath("data/proj_sheet_mask.bm",0);

  //for each frame, calculate the starting address
  for (UBYTE i = 0; i < PROJ_FRAMES; ++i) {
    s_pProjFrameAddr[i] = bobCalcFrameAddress(s_pBmCannon_Proj,      i * PROJ_H);
    s_pProjMaskAddr[i]  = bobCalcFrameAddress(s_pBmCannon_Proj_Mask, i * PROJ_H);
}

  bobManagerCreate(s_pMainBuffer->pScroll->pFront, s_pMainBuffer->pScroll->pBack, s_pMainBuffer->pScroll->uwBmAvailHeight); //32 is a random number choosen
  
  bobInit(&shipBob, 
  airship.bw, airship.bh, 1,
  bobCalcFrameAddress(s_pBmShipTest,0),bobCalcFrameAddress(s_pBmShipTest_Mask,0),
  xpos,ypos); //I *think* this is correct

  /*
    for each projectile up to MAX set the frame address to the first frame in the list.
  */
  for(short i = 0; i < MAX_PROJECTILES; i++){
    bobInit(&s_sBobProjectiles[i],
    PROJ_W, PROJ_H, 1,
    s_pProjFrameAddr[0], s_pProjMaskAddr[0],
    pXpos,pYpos); 
  }

  bobReallocateBuffers();

  //setup the sprite manager and enable the sprite DMA bit
  spriteManagerCreate(s_pView, 0, NULL);
  systemSetDmaBit(DMAB_SPRITE, 1);

  //create the mouse cursor
  pBmMouseCursorSrc = bitmapCreateFromPath("data/cursor.bm", 0);
  pBmMouseCursorData = bitmapCreate(16,16,2,BMF_INTERLEAVED | BMF_CLEAR);
  pSMouseCursor = spriteAdd(CURSOR_SPRITE_CHANNEL, pBmMouseCursorData);

  spriteSetEnabled(pSMouseCursor, 1);

  blitCopy(pBmMouseCursorSrc, 0,0,
  pBmMouseCursorData,0,0,16,16,MINTERM_COOKIE);

  /* create the text display buffers */
  
  //These a shorts 
  throttle_x = 999;
  throttle_y = 999;


  //convert to strings, then feed into the display buffers
  stringDecimalFromULong(throttle_x,displaybufferX);
  stringDecimalFromULong(throttle_y,displaybufferY);;
  //stringDecimalFromULong(throttle_x,ammobuffer);

  //then feed into the actual bitmap
  UIThrottleXBitmap = fontCreateTextBitMapFromStr(fallfontsmall, displaybufferX); 
  UIThrottleYBitmap = fontCreateTextBitMapFromStr(fallfontsmall, displaybufferY);
  UIVelocityXBitmap = fontCreateTextBitMapFromStr(fallfontsmall, displaybufferX);
  UIVelocityYBitmap = fontCreateTextBitMapFromStr(fallfontsmall, displaybufferY);
  UIPositionXBitmap = fontCreateTextBitMapFromStr(fallfontsmall, displaybufferX);
  UIPositionYBitmap = fontCreateTextBitMapFromStr(fallfontsmall, displaybufferY);
  UIWeaponDisplayBitmap = fontCreateTextBitMapFromStr(fallfontsmall,"machine_gun");
  UIAmmoTypeDisplayBitmap = fontCreateTextBitMapFromStr(fallfontsmall,"cannon_AP");
  UIAmmoCountDisplayBitmap = fontCreateTextBitMapFromStr(fallfontsmall,"999");
  UITotalAmmoDisplayBitmap = fontCreateTextBitMapFromStr(fallfontsmall,"9999");

  throttle_x = 0;
  throttle_y = 0;
  
  //put the active weapon on the display stright away.
  updateWeaponDisplay();
  updateProjectileDisplay();
  for(BYTE i = 0; i < 4; i++){
    updateAmmoDisplay();
  }
  updateTotalAmmoDisplay();

  //start the timer and the frame counter
  startTime = timerGet();
  
  frame_delay = 50 / 1000;
  testdt = fix16_div(fix16_from_int(50), fix16_from_int(1000));

  systemUnuse();
 
  //systemIsUsed();
  // Load the view
  tileBufferRedrawAll(s_pMainBuffer);
  
  viewLoad(s_pView);
}

void gameGsLoop(void) {

  // This will loop every frame
  if(keyCheck(KEY_ESCAPE)) {
    gameExit();
  }
  ULONG current_time = timerGet();
  
  ULONG dt = timerGetDelta(last_frame, current_time);
  if(dt < frame_delay){
    timerWaitUs((frame_delay - dt));
  }

  //get mouse cursor x/y coords.
  mouseX = mouseGetX(MOUSE_PORT_1);
  mouseY = mouseGetY(MOUSE_PORT_1);
  
  updateMousepos(mouseX,mouseY);

  //undraw the airship
  bobBegin(s_pMainBuffer->pScroll->pBack);

  //**calculate forces on the airship**

  //calculate the buoycany force for this altitude
  fix16_t bforce = cal_buoyancy_force(&constants, atmosphere.denisty, airship.volume);
  fix16_t force_gravity = cal_gravity_force(&constants, airship.dryMass);
  fix16_t y_drag = cal_y_drag_force(&atmosphere,airship);//need to confirm this 
  fix16_t x_drag = cal_x_drag_force(&atmosphere,airship);

  //calculate the engine thrust and the force from that on the X/Y axis 
  engine.thrust = cal_engine_thrust(&engine,&atmosphere,airship.yvel);//python used yvel so doing it here for consistantcy 
  fix16_t totalthurst = fix16_mul(engine.thrust, fix16_from_int(airship.engines));
  fix16_t enginethrust_y = fix16_mul(totalthurst, fix16_div(fix16_from_int(throttle_y), fix16_from_int(100)));
  fix16_t enginethrust_x = fix16_mul(totalthurst, fix16_div(fix16_from_int(throttle_x), fix16_from_int(100)));
  
  //calculate the netforce acting on the ship and the acceleration from that
  fix16_t net_force_y = fix16_add(fix16_sub(fix16_sub(bforce,force_gravity),y_drag),enginethrust_y);//some of these fix16 sub/add might need replaced 
  fix16_t net_force_x = fix16_sub(enginethrust_x,x_drag);
  
  //calculate the acceleration on the ship taking into account all the forces acting on it.
  fix16_t acceleration_y = fix16_div(net_force_y, fix16_from_int(airship.dryMass));
  fix16_t acceleration_x = fix16_div(net_force_x, fix16_from_int(airship.dryMass)); //mass will need to change to total once everything is added correctly
  
  #if AIRSHIP_DEBUG
    // logWrite("LOG Engine Thrust: %d\n", fix16_to_int(totalthurst));
    // logWrite("LOG Bforce: %d\n", fix16_to_int(bforce));
    // logWrite("LOG Net = %d\n", fix16_to_int(net_force_y));
    // logWrite("LOG Acceleration = %d\n",fix16_to_int(acceleration_y));
  #endif
  //sticking with Eular intergration 
  
  //add that acceleration to the velocity
  airship.yvel = fix16_add(airship.yvel, fix16_mul(acceleration_y, testdt));//yvel now 22% off due to the yvel being off and thus the drag is higher than it should be.
  airship.xvel = fix16_add(airship.xvel, fix16_mul(acceleration_x,testdt));
  
  //Cap the max velocity in both X and Y the Airship can travel, both as a physics thing and as a safety thing.
  fix16_t maxX = fix16_min(GAME_MAX_X_VEL, airship.xvel_max);
  fix16_t maxY = fix16_min(GAME_MAX_Y_VEL,airship.yvel_max);
  airship.yvel = fix16_clamp(airship.yvel, -maxY,maxY);
  airship.xvel = fix16_clamp(airship.xvel, -maxX, maxX);
  
  /*** Update the positions based on the velocity ***/
  
  //add checks to make sure the ship doesn't go off screen, if it does then stop adding to the position.
  airship.pos.y = fix16_add(airship.pos.y, fix16_mul(airship.yvel,testdt));
  airship.pos.x = fix16_add(airship.pos.x,fix16_mul(airship.xvel,testdt));

  //clamp the position to make sure it doesn't go off screen
  airship.pos.y = fix16_clamp(airship.pos.y, fix16_from_int(0), g_maxPosY_m);
  airship.pos.x = fix16_clamp(airship.pos.x, fix16_from_int(0), g_maxPosX_m);
  
  // //convert to screen.

  ypos = fix16_to_int(fix16_sub(g_maxPosY,m_to_px(airship.pos.y))); //Take the gPosMaxY which is the total Y length of the tilemap and sibtract from the so the airship starts at the bottom
  xpos = fix16_to_int(m_to_px(airship.pos.x));

  //update the position display on the score viewport
  updatePositionDisplay();
  
  #if AIRSHIP_DEBUG
    logWrite("LOG AirshipPOS %d\n", ypos);
  #endif

  //controls to move the player
  if(keyCheck(KEY_D)){  //move player right
    throttle_x +=1;
    updateThrottleDisplay();
  }
  if(keyCheck(KEY_A)){  //move player left
    throttle_x -=1;
    updateThrottleDisplay();
  }
  if(keyCheck(KEY_S)){ //move player down
    throttle_y +=1;
    updateThrottleDisplay();
  }
  if(keyCheck(KEY_W)){ //move player up
    throttle_y -=1;
    updateThrottleDisplay();
  }
  if(keyCheck(KEY_SPACE)){
    //convert the mouse pos to screen space and then fire the weapon at that position.
    short aimX = mouseX + (short)pCamera->uPos.uwX;
    short aimY = mouseY + (short)pCamera->uPos.uwY;
    
    //fire weapon
    fire_weapon(&airship,projectiles,&projectile_count,current_time,aimX,aimY);
    for(BYTE i = 0; i < 4; i++){
    updateAmmoDisplay();
    }
    //since projectile count is increased after weapon firing we need to select the previous array member.
    //since the increase always happens after a round is fired, no chance for a underflow

    //hmmmm this will still give a recoil if the space button is held down and the projectile is flying accross the screen.
    if(projectiles[projectile_count - 1].active > 0){
      Vector2D j = cal_recoil(&projectiles[projectile_count - 1]);

      airship.xvel = fix16_add(airship.xvel, fix16_mul(j.x, airship.dryMass));
      airship.yvel = fix16_add(airship.yvel, fix16_mul(j.y, airship.dryMass));
    }
 
  }

  if(keyCheck(KEY_R)){
    reload_weapon(&airship.weapons[airship.active_weapon],current_time);
    for(BYTE i = 0; i < 4; i++){
    updateAmmoDisplay();
    }
    updateTotalAmmoDisplay();
  }
  //switch the ammo types demo
  if(keyCheck(KEY_Q)){
    weapon_inst *w = &airship.weapons[airship.active_weapon];
    if(w->projectile == &cannonProj_HE){
      w->projectile = &cannonProj_AP;
    }
    else{
      w->projectile = &cannonProj_HE;
    }
    updateProjectileDisplay();
    for(BYTE i = 0; i < 4; i++){
    updateAmmoDisplay();
    }
    updateTotalAmmoDisplay();
  }

  //Swap the active weapon
  //is this actually swapping the active projectile too? it does at first but if you change the proj it doesn't afterwards.
  if(keyCheck(KEY_1)){
    airship.active_weapon = 0;
    updateWeaponDisplay();
    updateProjectileDisplay();
    for(BYTE i = 0; i < 4; i++){
    updateAmmoDisplay();
    }
    updateTotalAmmoDisplay();
  }
  if(keyCheck(KEY_2)){
    airship.active_weapon = 1;
    updateWeaponDisplay();
    updateProjectileDisplay();
    for(BYTE i = 0; i < 4; i++){
    updateAmmoDisplay();
    }
    updateTotalAmmoDisplay();
  }

  throttle_x = CLAMP(throttle_x, -99, 99);
  throttle_y = CLAMP(throttle_y, -99, 99);
  
  //update the bob positions with the ships xpos and ypos
  shipBob.sPos.uwX = xpos;
  shipBob.sPos.uwY = ypos;

  //update the projectiles logically.
  update_projectiles(projectiles,projectile_count,current_time,testdt);

  //update the projectiles graphically
  for(short i = 0; i < projectile_count; i++){
    if (projectiles[i].active == 0) continue; //skip inactive projectiles
    
    //convert from world space to screen space like with the airship.
    pYpos = fix16_to_int(fix16_sub(g_maxPosY,m_to_px(projectiles[i].pos.y)));
    pXpos = fix16_to_int(m_to_px(projectiles[i].pos.x));

     /* skip anything outside the visible window, so it never reaches the bob system */
    if (pXpos + PROJ_W <= (WORD)pCamera->uPos.uwX ||
        pXpos >= (WORD)pCamera->uPos.uwX + (WORD)s_pVpMain->uwWidth ||
        pYpos + PROJ_H <= (WORD)pCamera->uPos.uwY ||
        pYpos >= (WORD)pCamera->uPos.uwY + (WORD)s_pVpMain->uwHeight) {
        //logWrite("LOG Projectile %d offscreen, skipping bob update\n", i);
        continue;
    }

    //get the angle of the projectile and convert it to a frame index for the bob system, then set the bob frame and position.
    UBYTE dir = angle_to_frame(projectiles[i].angle);
    //using the bob index to get the offset to the start of the right projectiles artwork.
    UBYTE f = projectiles[i].def->bob_index * NUM_DIRS + dir;
    bobSetFrame(&s_sBobProjectiles[i], s_pProjFrameAddr[f], s_pProjMaskAddr[f]);

    s_sBobProjectiles[i].sPos.uwX = pXpos;
    s_sBobProjectiles[i].sPos.uwY = pYpos;
    bobPush(&s_sBobProjectiles[i]);
  }

  /*
    if we have reached the end of projectile array and the first projectile is inactive, loop back to 0. 
    If MAX_PROJECTILES is large enough, any projectiles still active at the end of the array will be finished processing
    before projectile_count could possbily come back.
  */
  if(projectile_count == MAX_PROJECTILES && projectiles[0].active == 0) projectile_count = 0;
  
  //check if the active weapon is reloading, if it is then call the reload function to update the reload timer and check if it's finished.
  if(airship.weapons[airship.active_weapon].reloading == 1){
    reload_weapon(&airship.weapons[airship.active_weapon],current_time);
  }
  
  //camera 
  cameraFollowTarget(pCamera, s_pVpMain, xpos, ypos);
  bobPush(&shipBob);
  bobEnd();

  //re-cal the atmosphere, force calculations
  update_temp(&atmosphere,&constants, airship.pos);
  update_pressure(&atmosphere,&constants, airship.pos);
  update_density(&atmosphere, &constants);
  updateVelocityDisplay();

  #if ATMOSPHERE_DEBUG
  logWrite("LOG Temp: %d\n", fix16_to_int(atmosphere.temperature));
  logWrite("LOG Pressure: %d\n", fix16_to_int(atmosphere.pressure ));
  logWrite("LOG Density: %d\n", fix16_to_int(atmosphere.denisty));
  #endif

  last_frame = current_time;
  //finished with all bobs
  bobPushingDone();
 
  viewProcessManagers(s_pView);
  copProcessBlocks();
  systemIdleBegin();
  vPortWaitForEnd(s_pVpMain);
  systemIdleEnd();
  }

void gameGsDestroy(void) {
  logBlockBegin("gameGsDestroy");
  systemUse();
  //need to add the bob destroy here.
  reset_projectiles(projectiles);
  bobManagerDestroy();
  bitmapDestroy(s_pBmShipTest);
  bitmapDestroy(s_pTiles);
  bitmapDestroy(s_pBmShipTest_Mask);
  systemSetDmaBit(DMAB_SPRITE, 0);
  spriteManagerDestroy();
  viewDestroy(s_pView);
  logBlockEnd("gameGsDestroy");
}

void lightHighScoreCheck(void) {//session based HS keeping until file system stuff cna be sorted.
  
}

void drawBackgroundTiles(int tile_data[HEIGHT][WIDTH]){
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            s_pMainBuffer->pTileData[x][y] = tile_data[y][x];
        }
    }
}

void updateMousepos(short mouseX, short mouseY){
  pSMouseCursor->wX = mouseX;
  pSMouseCursor->wY = mouseY;
    
  spriteRequestMetadataUpdate(pSMouseCursor);
  spriteProcess(pSMouseCursor);
  spriteProcessChannel(CURSOR_SPRITE_CHANNEL);
}

/**
 * Moves the camera to keep (wTargetX, wTargetY) within a margin of the
 * viewport edges. Correction is proportional to how far past the margin
 * the target is, so fast movement gets caught up rather than lagging.
 */

void cameraFollowTarget(tCameraManager *pCamera,tVPort *pVPort, WORD targetX, WORD targetY) {
  WORD wScreenX = targetX - pCamera->uPos.uwX; // ship pos relative to visible window
  WORD wScreenY = targetY - pCamera->uPos.uwY;

  WORD wDx = 0, wDy = 0;
  if(wScreenX < CAMERA_MARGIN_X) {
    wDx = wScreenX - CAMERA_MARGIN_X;   // negative: ship near left edge
  } else if(wScreenX > pVPort->uwWidth - CAMERA_MARGIN_X) {
    wDx = wScreenX - (pVPort->uwWidth - CAMERA_MARGIN_X);  // positive: ship near right edge
  }

  if(wScreenY < CAMERA_MARGIN_Y) {
    wDy = wScreenY - CAMERA_MARGIN_Y;   // negative: ship near top edge
  } else if(wScreenY > pVPort->uwHeight - CAMERA_MARGIN_Y) {
    wDy = wScreenY - (pVPort->uwHeight - CAMERA_MARGIN_Y);  // positive: ship near bottom edge
  }

  if(wDx || wDy) {
    cameraMoveBy(pCamera, wDx, wDy);
  }
}

//Takes a signed value and formats it into a string with a leading '-' if negative, or no sign if positive. The result is stored in the provided buffer.
void formatSignedValue(WORD value, char *buffer) {
  if(value < 0) {
    buffer[0] = '-';
    stringDecimalFromULong((ULONG)(-value), &buffer[1]);
  } else {
    stringDecimalFromULong((ULONG)value, buffer);
  }
}

//function to update the throttle display on the score viewport, called whenever the throttle values change.
void updateThrottleDisplay() {
  
  formatSignedValue(throttle_x, displaybufferX);
  formatSignedValue(throttle_y, displaybufferY);
  blitRect(s_pScoreBuffer->pBack, 15,10, UIThrottleXBitmap->uwActualWidth, UIThrottleXBitmap->uwActualHeight,0);
  blitRect(s_pScoreBuffer->pBack, 15,20, UIThrottleYBitmap->uwActualWidth, UIThrottleYBitmap->uwActualHeight,0);
  fontFillTextBitMap(fallfontsmall, UIThrottleXBitmap, displaybufferX);
  fontFillTextBitMap(fallfontsmall, UIThrottleYBitmap, displaybufferY);
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIThrottleXBitmap, 15,10, 30, FONT_COOKIE);
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIThrottleYBitmap, 15,20, 30, FONT_COOKIE);
}

void updateWeaponDisplay(){
  char newWeapon[15];
  
  strcpy(newWeapon,weapon_names[airship.weapons[airship.active_weapon].def->type]);

  blitRect(s_pScoreBuffer->pBack,160,10, UIWeaponDisplayBitmap->uwActualWidth,UIWeaponDisplayBitmap->uwActualHeight,0);//blanker to wipe previous entry
  fontFillTextBitMap(fallfontsmall,UIWeaponDisplayBitmap,newWeapon);
  fontDrawTextBitMap(s_pScoreBuffer->pBack,UIWeaponDisplayBitmap,160,10,30,FONT_LAZY);
}

void updateProjectileDisplay(){
  char newProj[15];

  strcpy(newProj,projectile_names[airship.weapons[airship.active_weapon].projectile->name]);
  blitRect(s_pScoreBuffer->pBack,160,20,UIAmmoTypeDisplayBitmap->uwActualWidth,UIAmmoTypeDisplayBitmap->uwActualHeight,0);
  fontFillTextBitMap(fallfontsmall,UIAmmoTypeDisplayBitmap,newProj);
  fontDrawTextBitMap(s_pScoreBuffer->pBack,UIAmmoTypeDisplayBitmap,160,20,30, FONT_LAZY);
}

void updateAmmoDisplay(){
  static UBYTE frameCounter = 0;
  if(++frameCounter < 4) return;   // ~12-13Hz at 50fps - plenty readable
  frameCounter = 0;

  char newMag[15];

  formatSignedValue(airship.weapons[airship.active_weapon].current_mag_count,newMag);
  
  blitRect(s_pScoreBuffer->pBack, 230,10,UIAmmoCountDisplayBitmap->uwActualWidth,UIAmmoCountDisplayBitmap->uwActualHeight,0);
  fontFillTextBitMap(fallfontsmall,UIAmmoCountDisplayBitmap,newMag);
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UIAmmoCountDisplayBitmap, 230,10,30, FONT_LAZY);
}

void updateTotalAmmoDisplay(){
  char newTotal[15];

  formatSignedValue(airship.weapons[airship.active_weapon].total_ammo,newTotal);
  blitRect(s_pScoreBuffer->pBack, 230,20,UITotalAmmoDisplayBitmap->uwActualWidth,UITotalAmmoDisplayBitmap->uwActualHeight,0);
  fontFillTextBitMap(fallfontsmall,UITotalAmmoDisplayBitmap,newTotal);
  fontDrawTextBitMap(s_pScoreBuffer->pBack, UITotalAmmoDisplayBitmap, 230,20,30, FONT_LAZY);
}

/*
  takes the velocity values from the airship struct and converts them to strings, then updates the display if they have changed since the last frame. 
*/
void updateVelocityDisplay() {
  
  static UBYTE frameCounter = 0;
  if(++frameCounter < 4) return;   // ~12-13Hz at 50fps - plenty readable
  frameCounter = 0;

  char newX[12]; //local character buffers
  char newY[12];
  //convert the signed velocity values to strings with proper formatting
  fix16_to_str(airship.xvel, newX, 2);
  fix16_to_str(airship.yvel, newY, 2);

  //compare the new values with the previous ones and update the display if they have changed
  if(strcmp(newX, displaybufferX) != 0) {
    strcpy(displaybufferX, newX);
    blitRect(s_pScoreBuffer->pBack, 50,10, UIVelocityXBitmap->uwActualWidth, UIVelocityXBitmap->uwActualHeight,0); //set to diff colour so i can see where the box is
    fontFillTextBitMap(fallfontsmall, UIVelocityXBitmap, displaybufferX);
    fontDrawTextBitMap(s_pScoreBuffer->pBack, UIVelocityXBitmap, 50,10, 30, FONT_LAZY);
  }

  if(strcmp(newY, displaybufferY) != 0) {
    strcpy(displaybufferY, newY);
    blitRect(s_pScoreBuffer->pBack, 50,20, UIVelocityYBitmap->uwActualWidth, UIVelocityYBitmap->uwActualHeight,0); //set to diff colour so i can see where the box is
    fontFillTextBitMap(fallfontsmall, UIVelocityYBitmap, displaybufferY);
    fontDrawTextBitMap(s_pScoreBuffer->pBack, UIVelocityYBitmap, 50,20, 30, FONT_LAZY);
  }

}

void updatePositionDisplay() {
  static UBYTE frameCounter = 0;
  if(++frameCounter < 4) return;   // ~12-13Hz at 50fps - plenty readable
  frameCounter = 0;

  char newX[12]; //local character buffers
  char newY[12];
  
  //doesn't need to be decimal since the position is in pixels
  formatSignedValue(fix16_to_int(airship.pos.x), newX);
  formatSignedValue(fix16_to_int(airship.pos.y), newY);

  //compare the new values with the previous ones and update the display if they have changed
  if(strcmp(newX, displaybufferX) != 0) {
    strcpy(displaybufferX, newX);
    blitRect(s_pScoreBuffer->pBack, 100,10, UIVelocityXBitmap->uwActualWidth, UIVelocityXBitmap->uwActualHeight,0); //set to diff colour so i can see where the box is
    fontFillTextBitMap(fallfontsmall, UIVelocityXBitmap, displaybufferX);
    fontDrawTextBitMap(s_pScoreBuffer->pBack, UIVelocityXBitmap, 100,10, 30, FONT_LAZY);
  }

  if(strcmp(newY, displaybufferY) != 0) {
    strcpy(displaybufferY, newY);
    blitRect(s_pScoreBuffer->pBack, 100,20, UIVelocityYBitmap->uwActualWidth, UIVelocityYBitmap->uwActualHeight,0); //set to diff colour so i can see where the box is
    fontFillTextBitMap(fallfontsmall, UIVelocityYBitmap, displaybufferY);
    fontDrawTextBitMap(s_pScoreBuffer->pBack, UIVelocityYBitmap, 100,20, 30, FONT_LAZY);
  }
}

//Clamp the position and velocity of an axis to ensure the object stays within bounds. If the position is out of bounds and the velocity is moving further out, the velocity is set to zero. 
void clampAxis(fix16_t *pPos, fix16_t *pVel, fix16_t max) {
  if(*pPos < 0 && *pVel < 0) *pVel = 0;
  else if(*pPos > max && *pVel > 0) *pVel = 0;
  *pPos = CLAMP(*pPos, 0, max);
}

fix16_t m_to_px(fix16_t m)  {
  return fix16_mul(m, fix16_from_int(PX_PER_M)); 
}

fix16_t px_to_m(fix16_t px) { 
  return fix16_mul(px, F16(1.0 / PX_PER_M)); 
}
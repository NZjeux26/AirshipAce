#ifndef _GAME_H_
#define _GAME_H_

#include <ace/utils/file.h>
#include <ace/managers/viewport/camera.h>
#include <fixmath/fix16.h>
#include "atmosphere.h"

//map size in tiles, 84x75 is 1344 tiles, at 16x16px per tile this is 1344*256 
#define PLAYFIELD_HEIGHT (256-32) //32 for the top viewport height
#define PLAYFIELD_WIDTH 320
#define WIDTH 84
#define HEIGHT 75
#define MAX_WEAPONS 8 //max weapons per ship, this is a placeholder until I can figure out how to do dynamic memory allocation
#define MAX_ENGINES 16
#define MAX_PROJECTILES 64       //Max projectiles allowed on screen, massive number so it wont be tirggered
#define NUM_DIRS 8
#define NUM_AMMO_TYPES 3 //This sets how many projectile types there are. All proj artwork is in one long sheet, this says how many there are. Each type is 64px high
#define PROJ_FRAMES (NUM_AMMO_TYPES * NUM_DIRS) //this gives how many indervidual frames of projs. Each 64px block has eight directions
#define STEPS_PER_RAD F16(4.0 / 3.14159265)

extern int tile_data[HEIGHT][WIDTH];
extern fix16_t g_maxPosY;
extern fix16_t g_maxPosX;
extern fix16_t g_maxPosY_m;
extern fix16_t g_maxPosX_m;

//will use the type for this to simplfy, make a matrix for compatiaibilty later when needed.

void gameGsCreate(void);
void gameGsLoop(void);
void gameGsDestroy(void);
void updatethrottle(UBYTE w);
void drawBackgroundTiles(int tile_data[HEIGHT][WIDTH]);
void cameraFollowTarget(tCameraManager *pCamera,tVPort *pVPort, WORD targetX, WORD targetY);
void formatSignedValue(WORD value, char *buffer);
void updateThrottleDisplay();
void updateVelocityDisplay();
void updatePositionDisplay();
void updateWeaponDisplay();
void updateProjectileDisplay();
void updateAmmoDisplay();
void updateTotalAmmoDisplay();
void clampAxis(fix16_t *pPos, fix16_t *pVel, fix16_t max);
void updateMousepos(short mouseX, short mouseY);
void createProjectiles(void);
fix16_t m_to_px(fix16_t m);
fix16_t px_to_m(fix16_t px);

typedef struct engine_obj{
    short mass;
    fix16_t fuel_flow;
    fix16_t prop_diameter;
    fix16_t prop_area;
    fix16_t prop_efficiency;
    fix16_t ve; //the velocity of the air behind the propeller at full speed, zero forward velocity
    fix16_t thrust;
} engine_obj;

//If it's the same between weapons or projectiles it's in the obj, if not it's in the instance
typedef struct {
    short mass;
    short damage;
    ULONG ttl;
    UBYTE behaviour;
    UBYTE name; //index for the proj name in the names enum for the UI
    UBYTE type; //types of weapons the proj is allowed to be with
    UBYTE bob_index; //The index to start bob drawing from. each proj has eight tiles of 16x8. 
} projectile_def;

typedef struct {
    Vector2D pos;           //Position
    fix16_t xvel, yvel;

    ULONG fired_time; //time the projectile was fired, used for calculating TTL

    const projectile_def *def;
    UBYTE active;
    UBYTE owner; //owner 0 = player, 1 = enemy, 2 = neutral
    fix16_t angle;
} projectile_inst;

typedef struct{
    short mass;         //mass of the weapon, to be added to an airship_obj WeaponMass
    UBYTE type;         //type of weapon, allows restriction of hardpoints to weapon types.
    UBYTE name;         //name index for the enum struct.
    short mag_size;     //Maximum amount of ammo this unit can store
    fix16_t muzzle_vel;   //how fast the object being shot out is, for both the bullet sprite and physics engine
    ULONG reload_time;  //How long the gun takes to reloadn(in frames)
    short fire_interval; //How many shots per frame it fires 
} weapon_def;

typedef struct{
    const weapon_def *def; //pointer to weapon def.
    const projectile_def *projectile; //pointer to projectile def. Moved here so proj can be changed per live weapon.
    short health;       //health of the weapon, placeholder
    short current_mag_count;
    short total_ammo;
    short cooldown_time;
    ULONG last_fire_time;
    short reload_timer;
    UBYTE reloading;
} weapon_inst;

typedef struct airship_obj{//struct for player parameters
    fix16_t length;         //Length of the airship for calculations
    fix16_t diameter;       //Diameter of the airship for calculations
    short bw;               //Rectangle width **This and the height will be what's actually drawn on screen and is also the hitbox
    short bh;               //Rectangle height
    fix16_t volume;         //volume of the airships envolpee
    fix16_t cd;
    fix16_t frontal_area;
    fix16_t lateral_area;
    short ballest;
    short dryMass;          //Dry mass of the airship
    short wetMass;          //Wet mass of the airship, this includes fuel, weapons, ammo, crew, cargo
    short cargoMass;        //Cargo mass
    short crew;             //amount of crew
    short crewMass;         //amount of crew in tons
    short weaponMass;       //mass of th weapon loadout
    short engines;          //amount of engines
    short health;           //health
    fix16_t xvel;           //x velocity **these should be updated to Vector2D for simplicity.
    fix16_t yvel;           //y velocity
    fix16_t xvel_max;       //max x velocity
    fix16_t yvel_max;       //max y velocity  
    Vector2D vel_max;
    Vector2D vel;
    Vector2D pos;           //Position
    weapon_inst weapons[MAX_WEAPONS]; //array of weapon instances, the size of this array is determined by the max_weapons variable
    engine_obj engine[MAX_ENGINES]; //array of engine instances, the size of this array is determined by the max_engines variable
    UBYTE weapon_count;      //amount of weapons currently on the ship
    UBYTE team;            //type of ship, AI or player.
    UBYTE active_weapon;      //index of the currently active weapon
} airship_obj;

#endif // _GAME_H_
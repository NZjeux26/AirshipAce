#ifndef _WEAPONS_H_
#define _WEAPONS_H_

#include <fixmath/fix16.h>
#include "game.h"

Vector2D cal_recoil(projectile_inst *projectile);
UBYTE fire_weapon(airship_obj *airship, projectile_inst projectiles[],short *projectile_count, ULONG current_time, short mouseX, short mouseY);
void update_projectiles(projectile_inst projectiles[],short projectile_count, ULONG current_time,fix16_t dt);
void reload_weapon(weapon_inst *weapon, ULONG current_time);
void reset_projectiles(projectile_inst projectiles[]);
void check_offscreen_projectile(projectile_inst *projectile, tCameraManager *pCamera,tVPort *pVPort);
void draw_projectiles(projectile_inst projectiles[],short projectile_count, tCameraManager *pCamera,tVPort *pVPort);
UBYTE angle_to_frame(fix16_t angle_rad);
#endif
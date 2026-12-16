#ifndef _ARMOURY_H_
#define _ARMOURY_H_

#include "game.h"

extern weapon_def     cannon, machineGun;
extern projectile_def cannonProj_HE, cannonProj_AP, machineGun_FMJ;

void createLightAirship(airship_obj *airship);
void createSimpleEngine(engine_obj *engine);
void createCannon_HE(projectile_def *proj);
void createCannon_AP(projectile_def *proj);
void createMG_FMJ(projectile_def *proj);
void createCannon(weapon_def *cannon);
void createMachineGun(weapon_def *machineGun);
void mountWeapon(weapon_inst *w, weapon_def *def, projectile_def *ammo, short total_ammo);

#endif
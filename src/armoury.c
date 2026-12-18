#include "game.h"
#include "weapons.h"
#include "armoury.h"

void mountWeapon(weapon_inst *w, weapon_def *def, projectile_def *ammo, short total_ammo){
    if (def->type != ammo->type) return;   /* the compatibility check you wanted */

    memset(w, 0, sizeof(*w));                /* zeroes cooldown, reload timer, reloading */

    w->def               = def;
    w->projectile        = ammo;
    w->health            = 100;
    w->total_ammo        = total_ammo;
    w->current_mag_count = def->mag_size;
}

void createSimpleEngine(engine_obj *engine){
    memset(engine, 0, sizeof(*engine));

    engine->mass = 2;
    engine->fuel_flow = F16(0.719);
    engine->prop_diameter = F16(2.032);
    engine->fuel_flow = F16(0.83);
    engine->fuel_flow = F16(0);
    engine->ve = F16(3.5);
    engine->prop_area = cal_prop_area(engine);
    engine->thrust = F16(0); //initial value for thrust, it's calculated each frame along with everything else.
}

void createCannon(weapon_def *cannon){
    memset(cannon, 0, sizeof(*cannon));
    
    cannon->mass = 8;
    cannon->type = 0;
    cannon->muzzle_vel = F16(20);
    cannon->mag_size = 40;
    cannon->fire_interval = 5;
    cannon->reload_time = 100; //in frames so 100 frames is 2sec
}

void createMachineGun(weapon_def *machineGun){
    memset(machineGun, 0, sizeof(*machineGun));

    machineGun->mass = 3;
    machineGun->type = 1;
    machineGun->muzzle_vel = F16(30);
    machineGun->mag_size = 100;
    machineGun->fire_interval = 3;
    machineGun->reload_time = 50;
}

void createCannon_HE(projectile_def *proj){
    memset(proj, 0, sizeof(*proj));

    proj->mass = 200;
    proj->damage = 15;
    proj->ttl = 100; //frames at 50fps
    proj->bob_index = 0;
    proj->name = 0;
    proj->type = 0;
}

void createCannon_AP(projectile_def *proj){
    memset(proj, 0, sizeof(*proj));

    proj->mass = 200;
    proj->damage = 20;
    proj->ttl = 100;
    proj->bob_index = 1;
    proj->name = 1;
    proj->type = 0;
}

void createMG_FMJ(projectile_def *proj){
    memset(proj, 0, sizeof(*proj));

    proj->mass = 5;
    proj->damage = 2;
    proj->ttl = 100;
    proj->bob_index = 2;
    proj->name = 2;
    proj->type = 1;
}

void createLightAirship(airship_obj *airship){
    memset(airship, 0, sizeof(*airship));
  
    airship->pos = createVector2D(px_to_m(F16(PLAYFIELD_WIDTH / 2)), F16(0));
    airship->vel_max = createVector2D(F16(5.0),F16(5.0));
    airship->vel = createVector2D(F16(0),F16(0));
    airship->bw = 16;
    airship->bh = 14;
    airship->length = F16(23.25);
    airship->diameter = F16(3.05);
    airship->volume = calculate_volume(airship->length,airship->diameter);
    airship->dryMass = 197;
    airship->numEngines = 4;
    airship->cd = F16(0.029);
    airship->frontal_area = calculate_frontal_area(airship->diameter);
    airship->lateral_area = calculate_lateral_area(airship->length,airship->diameter);
    airship->weapon_count = 1;
    airship->team = 0; //player team
    airship->active_weapon = 0; //set the active weapon to the first weapon in the array

    for (BYTE i = 0; i < airship->numEngines; i++) {
        createSimpleEngine(&airship->engine[i]);
    }
    airship->dryMass = airship->dryMass + airship->engine[0].mass * airship->numEngines;

    mountWeapon(&airship->weapons[0], &cannon,     &cannonProj_HE,   160);
    mountWeapon(&airship->weapons[1], &machineGun, &machineGun_FMJ,  500);
}
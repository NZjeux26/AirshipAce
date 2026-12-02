#include "atmosphere.h"
#include "weapons.h"
#include "game.h"
#include <fixmath/fix16.h>

/*
    Calculates the 2D recoil impulse vector 
    in the opposite direction of fire using the weapon's muzzle velocity, projectile mass, and firing angle.
*/
Vector2D cal_recoil(weapon_def *weapon, fix16_t angle){
    fix16_t impluse = fix16_mul(weapon->muzzle_vel, F16(weapon->projectile->mass));
    
    fix16_t recoil_x = -fix16_mul(impluse, fix16_cos(angle));
    fix16_t recoil_y = -fix16_mul(impluse, fix16_sin(angle));
    return (Vector2D){recoil_x, recoil_y};
}

static inline UBYTE projectile_out_of_world(const projectile_inst *p)
{
    return ((ULONG)p->pos.x > (ULONG)g_maxPosX_m ||
            (ULONG)p->pos.y > (ULONG)g_maxPosY_m);
}

//this function is to simply insteract with the structs, the forces calculations will be done in the game loop
//This function just gets the stats and passes them to a projectile instance, which then gets updated in another function.

//array of instances of projectiles, new projectile instances will be added, then in the update projectiles function loop through the array.
UBYTE fire_weapon(airship_obj *airship, projectile_inst projectiles[],short *projectile_count, ULONG current_time, short mouseX, short mouseY){
   
    //get the active weapon instance from the airship's weapons array
    weapon_inst *weapon = &airship->weapons[airship->active_weapon];
    
    //check if the weapon is reloading or has no ammo, if so return without firing
    if(weapon->reloading || weapon->current_mag_count <= 0) return 0;
    if(*projectile_count >= MAX_PROJECTILES) return 0; //check if the projectile array is full
    if(timerGetDelta(weapon->last_fire_time, current_time) < weapon->def->fire_interval) return 0; //check if the weapon is ready to fire based on its fire interval
    
    //calculate the angle to the mouse cursor from the airship's position
    //convert from world space to screen space
    fix16_t dx = fix16_sub(fix16_from_int(mouseX), m_to_px(airship->pos.x));
    fix16_t dy = fix16_sub(fix16_sub(g_maxPosY, fix16_from_int(mouseY)),m_to_px(airship->pos.y));

    //calculate the angle.
    fix16_t angle_to_mouse = fix16_atan2(dy,dx);

    //create a new projectile instance
    projectile_inst *new_proj = &projectiles[*projectile_count]; //get the next available projectile instance in the array
    memset(new_proj, 0, sizeof(*new_proj)); //clear the memory of the new projectile instance

    new_proj->def = weapon->def->projectile; //set the projectile definition to the weapon's projectile definition
    new_proj->active = 1; //set the projectile as active
    new_proj->owner = airship->team; //set the owner of the projectile to the airship's team
    new_proj->pos = airship->pos; //set the position of the projectile to the airship's position
    new_proj->angle = angle_to_mouse; //set the angle of the projectile based on the angle to the mouse cursor, In radians. Passed to recoil function.
    //set the x y velocity of the projectile based on the weapon's ship velocity + muzzle velocity and angle
    new_proj->xvel = fix16_mul(fix16_add(airship->xvel, weapon->def->muzzle_vel), fix16_cos(angle_to_mouse));
    new_proj->yvel = fix16_mul(fix16_add(airship->yvel, weapon->def->muzzle_vel), fix16_sin(angle_to_mouse)); 
    new_proj->fired_time = current_time; //set the time the projectile was fired

    (*projectile_count)++; //increment the count of projectiles

    // logWrite("aim: dx=%ld dy=%ld ang=%ld | xv=%ld yv=%ld | pos=%ld,%ld\n",
    //      (long)dx, (long)dy, (long)angle_to_mouse,
    //      (long)new_proj->xvel, (long)new_proj->yvel,
    //      (long)new_proj->pos.x, (long)new_proj->pos.y);

    weapon->current_mag_count--; //decrement the current magazine count of the weapon
    weapon->last_fire_time = current_time; //update the last fire time of the weapon
    return 1; //return success
}
/*
    go through the projectile list array and update all active projectiles
*/
void update_projectiles(projectile_inst projectiles[],short projectile_count, ULONG current_time,fix16_t dt){
 
   for(short i = 0; i < projectile_count; i++){
        if(projectiles[i].active < 1) continue; //if not active, continue
        // Check TTL based on fired_time and current_time
        if(current_time - projectiles[i].fired_time > projectiles[i].def->ttl){
            //logWrite("Projectile %i deactivated for TTL\n", i);
            projectiles[i].active = 0; // Deactivate if dead ttl
            continue;  //maybe to to inactive ? //how to decrease compare cost.
        } 
        // Update position
        projectiles[i].pos.x = fix16_add(projectiles[i].pos.x,fix16_mul(projectiles[i].xvel,dt));
        projectiles[i].pos.y = fix16_add(projectiles[i].pos.y,fix16_mul(projectiles[i].yvel,dt));
        // Check if the projectile is out of world bounds and deactivate it if so
        if(projectile_out_of_world(&projectiles[i])) {
           // logWrite("Projectile %i deactivated for bounds\n", i);
            projectiles[i].active = 0; // Deactivate if out of world bounds
        }
        //logWrite("Projectile %i X %i Y %i Xvel %i\n",projectile_count,fix16_to_int(projectiles[i].pos.x), fix16_to_int(projectiles[i].pos.y),fix16_to_int(projectiles[i].xvel));
   }
}

/*
    reloads the weapon if it is not already reloading, and if the magazine is not full and there is ammo left.
    Sets the reload timer based on the current time and the weapon's reload time.
    If the total ammo is greater than the magazine size, it fills the magazine and subtracts from the total ammo.
    If the total ammo is less than the magazine size, it fills the magazine with the remaining ammo and sets the total ammo to 0.
*/
void reload_weapon(weapon_inst *weapon, ULONG current_time){
   
    if(weapon->current_mag_count >= weapon->def->mag_size) return; //if magazine is full, return
    if(weapon->total_ammo <= 0) return; //if no ammo left, return

    if(!weapon->reloading){
        logWrite("LOG Weapon reloading\n");
        weapon->reloading = 1; //set the weapon as reloading
        weapon->reload_timer = current_time; 
    }
    //check if the reload timer has finished, if not return
    if(timerGetDelta(weapon->reload_timer, current_time) < weapon->def->reload_time){
        //logWrite("LOG Weapon Reloading, time left: %d\n", weapon->def->reload_time - timerGetDelta(weapon->reload_timer, current_time));
        return; //if the reload timer is less than the reload time, return
    } else {
        //if the total_ammo > the mag_size, then we can just fill the magazine and subtract from total_ammo
        if(weapon->total_ammo >= weapon->def->mag_size){
            short remainder = weapon->def->mag_size - weapon->current_mag_count;
            weapon->current_mag_count = weapon->def->mag_size; //fill the magazine
            weapon->total_ammo -= remainder; //subtract from total ammo
        } else {
            //if the total_ammo < the mag_size, then we can just fill the magazine with the remaining ammo and set total_ammo to 0
            weapon->current_mag_count = weapon->total_ammo; //fill the magazine with remaining ammo
            weapon->total_ammo = 0; //set total ammo to 0
        }   
        weapon->reloading = 0; //signal the weapon is no longer reloading.
    }
}

/*
    resets all projectile instances in the array to their default state.
*/
void reset_projectiles(projectile_inst projectiles[]){
    for(short i = 0; i < MAX_PROJECTILES; i++){
        memset(&projectiles[i], 0, sizeof(projectiles[i])); //clear the memory of the projectile instance
    }
}

/*
    calculates if the projectile is offscreen based on the camera's position and the viewport's dimensions.
    If the projectile is offscreen, it is deactivated.
*/
void check_offscreen_projectile(projectile_inst *projectile, tCameraManager *pCamera,tVPort *pVPort){
      /* world -> buffer pixels, identical to the draw loop */
    WORD bufX = fix16_to_int(m_to_px(projectile->pos.x));
    WORD bufY = fix16_to_int(fix16_sub(g_maxPosY, m_to_px(projectile->pos.y)));

    /* buffer -> visible screen */
    WORD screenX = bufX - (WORD)pCamera->uPos.uwX;
    WORD screenY = bufY - (WORD)pCamera->uPos.uwY;

    /* margin so a bullet is only removed once it's fully off the edge */
    if (screenX < -16 || screenX > (WORD)pVPort->uwWidth ||
        screenY < -16 || screenY > (WORD)pVPort->uwHeight) {
        projectile->active = 0;
    }
}
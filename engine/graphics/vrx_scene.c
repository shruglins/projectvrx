/* Scene from simulation state. See vrx_scene.h. */

#include "graphics/vrx_scene.h"

void vrx_scene_set_car(vrx_render_scene *scene, const vrx_sim_state *sim)
{
    vrx_scene_set_body(scene, &sim->vehicle, sim->tick);
}

void vrx_scene_set_body(vrx_render_scene *scene, const vrx_vehicle_state *v,
                        uint32_t tick)
{
    int i;

    for (i = 0; i < 3; i++) {
        scene->car_position[i] = v->position[i];
    }
    scene->car_yaw = v->rotation[0];
    scene->car_pitch = v->rotation[1];
    scene->car_roll = v->rotation[2];
    scene->car_steer = v->steering_angle;
    for (i = 0; i < 4; i++) {
        scene->wheel_suspension[i] = v->suspension_length[i];
        scene->wheel_speed[i] = v->wheel_speed[i];
    }
    scene->sim_tick = tick;
    scene->car_braking = v->brake > VRX_ZERO;
}

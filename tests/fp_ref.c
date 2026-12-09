#include "fp_ref.h"
#include <math.h>
#include "physics/vrx_physics.h"  /* S2b constants (ref_from_fx mirrors them) */

/* Strict C99 libc may not define M_PI; use our own constant. */
#define FP_REF_TAU 6.283185307179586476925286766559

double ref_sin(double turns) { return sin(turns * FP_REF_TAU); }
double ref_cos(double turns) { return cos(turns * FP_REF_TAU); }

double ref_atan2_turns(double y, double x)
{
    double a = atan2(y, x) / FP_REF_TAU * 65536.0;
    if (a < 0.0) a += 65536.0;
    if (a >= 65536.0) a = 0.0;
    return a;
}

ref_vec3 ref_vec3_add(ref_vec3 a, ref_vec3 b) { ref_vec3 r = {a.x+b.x, a.y+b.y, a.z+b.z}; return r; }
ref_vec3 ref_vec3_sub(ref_vec3 a, ref_vec3 b) { ref_vec3 r = {a.x-b.x, a.y-b.y, a.z-b.z}; return r; }
ref_vec3 ref_vec3_scale(ref_vec3 v, double s) { ref_vec3 r = {v.x*s, v.y*s, v.z*s}; return r; }
double ref_vec3_dot(ref_vec3 a, ref_vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
ref_vec3 ref_vec3_cross(ref_vec3 a, ref_vec3 b)
{
    /* Left-handed project convention (docs/coordinate_system.md):
     * +X cross +Y = -Z, i.e. negated standard algebraic form. */
    ref_vec3 r;
    r.x = a.z*b.y - a.y*b.z;
    r.y = a.x*b.z - a.z*b.x;
    r.z = a.y*b.x - a.x*b.y;
    return r;
}
double ref_vec3_len(ref_vec3 v) { return sqrt(v.x*v.x + v.y*v.y + v.z*v.z); }

ref_mat3 ref_mat3_identity(void)
{
    ref_mat3 r;
    r.m[0][0] = 1; r.m[0][1] = 0; r.m[0][2] = 0;
    r.m[1][0] = 0; r.m[1][1] = 1; r.m[1][2] = 0;
    r.m[2][0] = 0; r.m[2][1] = 0; r.m[2][2] = 1;
    return r;
}

ref_mat3 ref_mat3_rot_x(double turns)
{
    double c = ref_cos(turns), s = ref_sin(turns);
    ref_mat3 r;
    r.m[0][0]=1; r.m[0][1]=0; r.m[0][2]=0;
    r.m[1][0]=0; r.m[1][1]=c; r.m[1][2]=s;
    r.m[2][0]=0; r.m[2][1]=-s; r.m[2][2]=c;
    return r;
}

ref_mat3 ref_mat3_rot_y(double turns)
{
    double c = ref_cos(turns), s = ref_sin(turns);
    ref_mat3 r;
    r.m[0][0]=c;  r.m[0][1]=0; r.m[0][2]=s;
    r.m[1][0]=0;  r.m[1][1]=1; r.m[1][2]=0;
    r.m[2][0]=-s; r.m[2][1]=0; r.m[2][2]=c;
    return r;
}

ref_mat3 ref_mat3_rot_z(double turns)
{
    double c = ref_cos(turns), s = ref_sin(turns);
    ref_mat3 r;
    r.m[0][0]=c;  r.m[0][1]=s; r.m[0][2]=0;
    r.m[1][0]=-s; r.m[1][1]=c; r.m[1][2]=0;
    r.m[2][0]=0;  r.m[2][1]=0; r.m[2][2]=1;
    return r;
}

/* Intrinsic body-axis order yaw -> pitch -> roll (docs/coordinate_system.md). */
ref_mat3 ref_mat3_from_euler(double yaw, double pitch, double roll)
{
    return ref_mat3_mul(ref_mat3_rot_y(yaw),
                        ref_mat3_mul(ref_mat3_rot_x(pitch),
                                     ref_mat3_rot_z(roll)));
}

ref_mat3 ref_mat3_mul(ref_mat3 a, ref_mat3 b)
{
    ref_mat3 r;
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) {
            double s = 0.0;
            int k;
            for (k = 0; k < 3; k++)
                s += a.m[i][k] * b.m[k][j];
            r.m[i][j] = s;
        }
    return r;
}

ref_vec3 ref_mat3_xform(ref_mat3 a, ref_vec3 v)
{
    ref_vec3 r;
    r.x = a.m[0][0]*v.x + a.m[0][1]*v.y + a.m[0][2]*v.z;
    r.y = a.m[1][0]*v.x + a.m[1][1]*v.y + a.m[1][2]*v.z;
    r.z = a.m[2][0]*v.x + a.m[2][1]*v.y + a.m[2][2]*v.z;
    return r;
}

/* S2a reference ops (docs/physics.md).
 *
 * Moment: the power-consistent generator form used by vrx_phys_moment -
 * NOT the cross product. For the project's left-handed rotation
 * generators the left-handed cross product fx_vec3_cross(r, F) agrees on
 * pitch/roll but is sign-flipped about the yaw axis, so
 *     M = ( cross(r,F).x, -cross(r,F).y, cross(r,F).z ).
 * Both F and r are in world-frame SI units (N, m); the result is N*m. */
ref_vec3 ref_phys_moment(ref_vec3 F, ref_vec3 r)
{
    ref_vec3 M;
    M.x = F.y * r.z - F.z * r.y;
    M.y = F.x * r.z - F.z * r.x;
    M.z = F.x * r.y - F.y * r.x;
    return M;
}

/* One Euler angle advanced by omega*dt radians, in 16-bit turn units
 * (un-rounded real value; the fx32 version rounds twice). */
double ref_angle_delta_turns(double omega_rad_s, double dt_s)
{
    return omega_rad_s * dt_s / FP_REF_TAU * 65536.0;
}

/* ---- S2b suspension reference ops ------------------------------------
 * Exact double mirrors of engine/physics/vrx_physics.c; the same Q16.16
 * constants are lifted through ref_from_fx so comparison tests isolate
 * fixed-point rounding from the model. */

ref_vec3 ref_phys_point_velocity(ref_vec3 v, ref_vec3 omega, ref_vec3 r)
{
    ref_vec3 vp;
    vp.x = v.x + omega.y * r.z + omega.z * r.y;
    vp.y = v.y + omega.x * r.z - omega.z * r.x;
    vp.z = v.z - omega.y * r.x - omega.x * r.y;
    return vp;
}

ref_vec3 ref_phys_wheel_mount_body(int wheel)
{
    ref_vec3 out;
    double track_half = ref_from_fx(VRX_PHYS_TRACK_HALF);
    double mount_drop = ref_from_fx(VRX_PHYS_MOUNT_DROP);
    out.x = (wheel & 1) ? track_half : -track_half;
    out.y = -mount_drop;
    out.z = (wheel < 2) ? ref_from_fx(VRX_PHYS_WB_FRONT)
                        : -ref_from_fx(VRX_PHYS_WB_REAR);
    return out;
}

ref_wheel_contact ref_wheel_solve(double pos_y, double yaw, double pitch,
                                  double roll, ref_vec3 vel, ref_vec3 omega,
                                  int wheel, double ground_y)
{
    ref_wheel_contact c;
    ref_mat3 R = ref_mat3_from_euler(yaw, pitch, roll);
    ref_vec3 mount = ref_mat3_xform(R, ref_phys_wheel_mount_body(wheel));
    ref_vec3 down = ref_mat3_xform(R, (ref_vec3){ 0.0, -1.0, 0.0 });
    double sus_free = ref_from_fx(VRX_PHYS_SUS_FREE);
    double sus_min  = ref_from_fx(VRX_PHYS_SUS_MIN);
    double sus_max  = ref_from_fx(VRX_PHYS_SUS_MAX);
    double spring_rate = ref_from_fx(VRX_PHYS_SPRING_RATE);
    double damping     = ref_from_fx(VRX_PHYS_DAMPING);
    double load_max    = ref_from_fx(VRX_PHYS_LOAD_MAX);
    double L_raw, compression, comp_rate, load;

    c.in_contact = 0;
    c.length = sus_max;
    c.load = 0.0;

    if (down.y <= -0.1) {
        L_raw = (ground_y - (pos_y + mount.y)) / down.y;
        if (L_raw > sus_max) {
            c.in_contact = 0;                 /* airborne: full droop */
            c.length = sus_max;
        } else if (L_raw < 0.0) {
            c.in_contact = 0;                 /* mount below ground */
            c.length = sus_min;
        } else {
            c.in_contact = 1;
            c.length = (L_raw < sus_min) ? sus_min : L_raw;
        }
    }

    c.r_contact.x = mount.x + c.length * down.x;
    c.r_contact.y = mount.y + c.length * down.y;
    c.r_contact.z = mount.z + c.length * down.z;

    if (c.in_contact) {
        ref_vec3 v_mount = ref_phys_point_velocity(vel, omega, mount);
        /* D-S2b-8: length rate of change on a static ground plane -
         * comp_rate = v_mount.y / down.y. The full dot product would add
         * v_z*sin(pitch): the ray contact point slides along the ground as
         * the car moves, and that sliding is not suspension compression. */
        comp_rate = v_mount.y / down.y;
        compression = sus_free - c.length;
        load = spring_rate * compression + damping * comp_rate;
        if (load < 0.0)         load = 0.0;
        else if (load > load_max) load = load_max;
        c.load = load;
    }
    return c;
}

void ref_suspension_static(double mass, double gravity, double wb_front,
                           double wb_rear, double spring_rate, double sus_free,
                           double loads[4], double lengths[4])
{
    double wb = wb_front + wb_rear;
    double two_wb = wb + wb;
    double mg = mass * gravity;
    double load_f = mg * (wb_rear / two_wb);
    double load_r = mg * (wb_front / two_wb);
    double comp_f = load_f / spring_rate;
    double comp_r = load_r / spring_rate;
    loads[0] = loads[1] = load_f;
    loads[2] = loads[3] = load_r;
    lengths[0] = lengths[1] = sus_free - comp_f;
    lengths[2] = lengths[3] = sus_free - comp_r;
}

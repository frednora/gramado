// proj.c
// Projection support.
// Created by Fred Nora.

#include "../gram3d.h"


struct gr_projection_d  *CurrentProjection;
struct n3d_mat4x4_d  matProj;

// ===================================================

// #test
// Perspective projection
// Credits: Pikuma Youtube Channel
// See:
// https://www.youtube.com/watch?v=EqNcqBdrNyI

struct n3d_mat4x4_d *mat4_make_perspective (
    float fov,
    float aspect,
    float znear,
    float zfar )
{
    struct n3d_mat4x4_d m = {{{0.0f}}};

// (h/w) *  1 / tan(fov/2)                0             0                 0
//                       0   1 / tan(fov/2)
//                       0                0    zf/(zf-zn)  (-zf*zn)/(zf-zn) 
//                       0                0             1                 0

    m.m[0][0] = aspect * ( 1 / tan(fov/2) );
    m.m[1][1] = 1 / tan(fov/2);
    m.m[2][2] = zfar / (zfar-znear);
    m.m[2][3] = (-zfar * znear) / (zfar - znear);
    m.m[3][2] = 1.0f;

    return (struct n3d_mat4x4_d *) &m;
}





int projection_initialize(void)
{
// Not using float.

// See: 
// gr_projection_d

    CurrentProjection = (void *) malloc ( sizeof( struct gr_projection_d ) );
    if ( (void*) CurrentProjection == NULL ){
        printf("projection_initialize: CurrentProjection\n");
        exit(1);
    }

    if ( (void*) gr_dc == NULL){
        printf("projection_initialize: gr_dc\n");
        exit(1);
    }
    if (gr_dc->initialized != TRUE){
        printf("projection_initialize: gr_dc->initialized\n");
        exit(1);
    }

// Use the default dc.
    CurrentProjection->dc = gr_dc;
    CurrentProjection->initialized = FALSE;
    // #todo: Perspective or orthogonal
    CurrentProjection->type = 1; 

//
// Orthographic projection plane
//

// #importante:
// Podemos alterar as informações do plano de projeção
// mas o plano obtido pelas características do dispositivo
// são dependentes do dispositivos.
// Do mesmo modo que podemos ter uma tela virtual.

    CurrentProjection->l = gr_dc->absolute_x;
    CurrentProjection->t = gr_dc->absolute_y;
    CurrentProjection->w = gr_dc->width;
    CurrentProjection->h = gr_dc->height;

    CurrentProjection->r = gr_dc->right;
    CurrentProjection->b = gr_dc->bottom;

// z range.
    CurrentProjection->zNear  = gr_dc->znear;
    CurrentProjection->zFar   = gr_dc->zfar;
    CurrentProjection->zRange = gr_dc->zrange;

    //CurrentProjection->angle_of_view = ?;
    //CurrentProjection->ar = ?;
    //CurrentProjection->frustrum_apex = ?;
    //CurrentProjection->frustrum_view = ?;

    //...

    CurrentProjection->used = TRUE;
    CurrentProjection->magic = 1234;
    CurrentProjection->initialized = TRUE;

    return 0;
}




// Projection view.
// Changing the view for a given projection.
int view (struct gr_projection_d *projection, int near, int far)
{
    if ( (void*) projection == NULL ){
        printf("view: projection\n");
        return -1;
    }
    if (projection->initialized != TRUE){
        printf("view: initialized\n");
        return -1;
    }

    CurrentProjection->zNear  = (int) near;
    CurrentProjection->zFar   = (int) far;
    CurrentProjection->zRange = 
         (int) (CurrentProjection->zFar - CurrentProjection->zNear);

    return 0;
}

int 
gr_depth_range(
    struct gr_projection_d *projection, 
    int near, 
    int far)
{
    return (int) view(projection,near,far);
}

// Limites da profundidade usada pelo raster.
// See: view().
void 
gwsDepthRange(
    int minZ,     // near
    int maxZ)     // far
{
// Changing the view for the current projection
    gr_depth_range(CurrentProjection,minZ,maxZ);
}

// Model Transform
// Applies local object transforms (rotation, translation, scaling).
void 
workerModelTransform(
    struct n3d_vec_d *in,
    struct n3d_vec_d *out,
    struct n3d_mat4x4_d *modelMatrix)
{
    gr_MultiplyAndProjectVector(in, out, modelMatrix);
}


// View Transform (Camera LookAt)
// Builds a view matrix from camera position, target, and up vector.

void 
workerViewTransform(
    struct n3d_vec_d *in,
    struct n3d_vec_d *out,
    struct n3d_mat4x4_d *viewMatrix)
{
    gr_MultiplyAndProjectVector(in, out, viewMatrix);
}


// Projection (Perspective)
// Applies perspective shrink and aspect ratio correction.
void 
workerProjection(
    struct n3d_vec_d *in,
    struct n3d_vec_d *out,
    struct n3d_mat4x4_d *projMatrix)
{
    gr_MultiplyAndProjectVector(in, out, projMatrix);
    // Perspective divide is already inside gr_MultiplyAndProjectVector
}

// Viewport Transform
// Maps normalized device coordinates (NDC) into screen coordinates.

void 
workerViewportTransform(
    struct n3d_vec_d *in,
    int *screenX, int *screenY,
    int screenWidth, int screenHeight)
{
    *screenX = (int)((in->x + 1.0f) * 0.5f * screenWidth);
    *screenY = (int)((1.0f - in->y) * 0.5f * screenHeight);
}


// ======================================================
// Using float.

/*
Pipeline
 + Model transform: object → world.
 + View transform: world → camera (using cameraF.viewMatrix).
 + Projection transform: camera → clip space (using cameraF.projection->matProj).
 + Viewport transform: clip space → screen coordinates.
 + Rasterizer: fillTriangle0.
*/

// A complete pipeline is: 
// model → view → projection → viewport → rasterization. 

int 
grInitializeProjection(
    float znear, 
    float zfar, 
    float fov,
    unsigned long width,
    unsigned long height,
    float scalefactor )
{
// Projection Matrix
    float fNear = (float) znear;  //0.1f;
    float fFar  = (float) zfar;   //1000.0f;
    float fFov = (float) fov;     //90.0f;

    CurrentProjectionF.initialized = FALSE;

    CurrentProjectionF.znear = (float) znear;
    CurrentProjectionF.zfar  = (float) zfar;
    CurrentProjectionF.fov   = (float) fov;

// % da tela.
    if ( (float) scalefactor <= 0.0f ){
        scalefactor = (float) 0.5f;   // default
    }
    CurrentProjectionF.scale_factor = (float) scalefactor;

// fail
// Division by '0'.
    if (height == 0){
        return -1;
    }

    float fAspectRatio = (float) width / (float) height;
    //float fAspectRatio = (float) 800 / (float) 600;
    //float fAspectRatio = (float)ScreenHeight() / (float)ScreenWidth();

    CurrentProjectionF.width = (unsigned long) (width & 0xFFFFFFFF);
    CurrentProjectionF.height = (unsigned long) (height & 0xFFFFFFFF);
    CurrentProjectionF.ar = (float) fAspectRatio;

// :::: The fov scaling factor. ::::
// Quanto menor for o angulo, maior será o objeto.
// fov in radient.
// 1/tan(fov/2)

    float fFovRad = 
        1.0f / tanf(fFov * 0.5f / 180.0f * 3.14159f);
    //float fFovRad = 1.0f / tanf(fFov * 0.5f / 180.0f * 3.14159f);

    // #bugbug
    // Actually this is our scale factor for x and y,
    // but this value is not working fine.
    // Se we are using somethig between 0.01f and 2.0f.
    //CurrentProjectionF.scale_factor = fFovRad;

    // afx
    matProj.m[0][0] = (float) (fAspectRatio * fFovRad);
    // fy
    matProj.m[1][1] = (float) fFovRad;
    // #todo: Here we are normalizing the z values.
    // The purpose is using values in a range of 0~1.
    //matProj.m[2][2] = (float) (fFar / (fFar - fNear));
    // #test: This is how its done in other conventional engines.
     matProj.m[2][2] = (fFar + fNear) / (fFar - fNear);

    //#bugbug: Talvez os 2 abaixo estão invertidos.
    matProj.m[2][3] = (float) 1.0f;

    //matProj.m[3][2] = (float) ((-fFar * fNear) / (fFar - fNear));
    // #test: This is how its done in other conventional engines.
    matProj.m[3][2] = (-2 * fFar * fNear) / (fFar - fNear);

    matProj.m[3][3] = (float) 0.0f;

    CurrentProjectionF.initialized = TRUE;

    return 0;
}


// Reinitialize projection dynamically
// Called when camera zoom or screen size changes
void workerReinitializeProjection(float znear, float zfar, float fov)
{
    unsigned long deviceWidth  = gws_get_device_width();
    unsigned long deviceHeight = gws_get_device_height();

    if (deviceWidth == 0 || deviceHeight == 0) {
        printf("workerReinitializeProjection: invalid device size\n");
        return;
    }

    // Use current scale factor or fallback
    float scale = CurrentProjectionF.scale_factor;
    if (scale <= 0.0f) scale = 0.5f;

    // Reinitialize projection matrix (float version)
    grInitializeProjection(
        znear,
        zfar,
        fov,
        (unsigned long)(deviceWidth & 0xFFFFFFFF),
        (unsigned long)(deviceHeight & 0xFFFFFFFF),
        scale
    );
}










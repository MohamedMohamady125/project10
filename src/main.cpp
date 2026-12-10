// ============================================================================
// main.cpp  -  CST-310 Project 10 (Advanced Shaders 2 - FINAL PROJECT)
// Author: Mohamed Mohamady
// Course: CST-310 Graphics Processing - Grand Canyon University
//
// A continuation of Project 9. The same three objects (sphere, cube, cylinder)
// rest on a checkerboard ground, but each one is now drawn with a DIFFERENT
// texture-based shader, and a keyboard-driven virtual camera flies around the
// scene so the effects can be inspected from every angle:
//
//   * SPHERE   -> Environment Mapping (Cube Mapping)  [shaders/envmap.*]
//                 reflects a six-face sky cube map (reflection + Fresnel +
//                 refraction), like a chrome/glass ball.
//   * CUBE     -> Parallax (Occlusion) Mapping         [shaders/parallax.*]
//                 fakes real brick relief from a height field by marching the
//                 tangent-space view ray through it.
//   * CYLINDER -> Bump Mapping                          [shaders/bump.*]
//                 perturbs the normal from the height field's gradient so the
//                 smooth cylinder looks carved, with no extra geometry.
//   * GROUND   -> procedural checkerboard               [shaders/ground.*]
//   * SKY      -> the cube map drawn as the background  [shaders/skybox.*]
//
// Toolchain matches the CST-310 examples: GLFW (window/input) + GLEW (GL entry
// points) + a small Shader class that loads a .vs/.frag pair. Geometry is
// generated in code with per-vertex tangents (needed for tangent-space mapping).
// Images are loaded with stb_image; screenshots are written with stb_image_write.
// A small column-major mat4/mat3/vec3 helper set keeps the math explicit (no GLM).
// ============================================================================

#define GL_SILENCE_DEPRECATION
#include <GL/glew.h>
#include <GLFW/glfw3.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Shader.h"

// ===========================================================================
// Minimal math: vec3, a column-major 4x4 matrix, and a 3x3 for normal matrices.
// Element (row r, col c) of a mat4 lives at m[c*4 + r]; of a mat3 at m[c*3 + r].
// ===========================================================================
struct Vec3 { float x, y, z; Vec3(float X=0, float Y=0, float Z=0):x(X),y(Y),z(Z){} };
struct Mat4 { float m[16]; Mat4(){ for(int i=0;i<16;++i) m[i]=0.0f; } };
struct Mat3 { float m[9];  Mat3(){ for(int i=0;i<9;++i)  m[i]=0.0f; } };

static Mat4 identity() { Mat4 r; r.m[0]=r.m[5]=r.m[10]=r.m[15]=1.0f; return r; }

static Mat4 mul(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int c=0;c<4;++c) for (int row=0;row<4;++row) {
        float s=0.0f; for (int k=0;k<4;++k) s += a.m[k*4+row]*b.m[c*4+k];
        r.m[c*4+row]=s;
    }
    return r;
}
static Mat4 translate(float tx,float ty,float tz){ Mat4 r=identity(); r.m[12]=tx; r.m[13]=ty; r.m[14]=tz; return r; }
static Mat4 scale(float sx,float sy,float sz){ Mat4 r=identity(); r.m[0]=sx; r.m[5]=sy; r.m[10]=sz; return r; }
static Mat4 rotX(float d){ float a=d*3.14159265359f/180.0f,c=cosf(a),s=sinf(a); Mat4 r=identity(); r.m[5]=c; r.m[9]=-s; r.m[6]=s; r.m[10]=c; return r; }
static Mat4 rotY(float d){ float a=d*3.14159265359f/180.0f,c=cosf(a),s=sinf(a); Mat4 r=identity(); r.m[0]=c; r.m[8]=s; r.m[2]=-s; r.m[10]=c; return r; }
static Mat4 rotZ(float d){ float a=d*3.14159265359f/180.0f,c=cosf(a),s=sinf(a); Mat4 r=identity(); r.m[0]=c; r.m[4]=-s; r.m[1]=s; r.m[5]=c; return r; }
static Mat4 transpose(const Mat4& a){ Mat4 r; for(int c=0;c<4;++c)for(int row=0;row<4;++row) r.m[c*4+row]=a.m[row*4+c]; return r; }

static Mat4 perspective(float fovyDeg,float aspect,float znear,float zfar){
    float f = 1.0f / tanf(fovyDeg*3.14159265359f/360.0f);
    Mat4 r;
    r.m[0]=f/aspect; r.m[5]=f;
    r.m[10]=(zfar+znear)/(znear-zfar); r.m[11]=-1.0f;
    r.m[14]=(2.0f*zfar*znear)/(znear-zfar);
    return r;
}

// Upper-left 3x3 of a mat4.
static Mat3 toMat3(const Mat4& a){
    Mat3 r;
    r.m[0]=a.m[0]; r.m[1]=a.m[1]; r.m[2]=a.m[2];
    r.m[3]=a.m[4]; r.m[4]=a.m[5]; r.m[5]=a.m[6];
    r.m[6]=a.m[8]; r.m[7]=a.m[9]; r.m[8]=a.m[10];
    return r;
}
// Normal matrix = transpose(inverse(upper-left 3x3 of model)). Correct for the
// non-uniformly scaled cylinder (0.8, 2.0, 0.8); for uniform scales it reduces
// to the rotation part. Column-major access: a(row,col) = m[col*3+row].
static Mat3 normalMatrix(const Mat4& model){
    Mat3 a = toMat3(model);
    float a00=a.m[0],a10=a.m[1],a20=a.m[2];
    float a01=a.m[3],a11=a.m[4],a21=a.m[5];
    float a02=a.m[6],a12=a.m[7],a22=a.m[8];
    float det = a00*(a11*a22-a21*a12) - a01*(a10*a22-a20*a12) + a02*(a10*a21-a20*a11);
    float inv = (fabsf(det) > 1e-8f) ? 1.0f/det : 0.0f;
    // cofactor / det gives inverse; we then store it transposed (= normal matrix).
    Mat3 n;
    n.m[0] =  (a11*a22 - a21*a12)*inv;   // col0
    n.m[1] = -(a01*a22 - a21*a02)*inv;
    n.m[2] =  (a01*a12 - a11*a02)*inv;
    n.m[3] = -(a10*a22 - a20*a12)*inv;   // col1
    n.m[4] =  (a00*a22 - a20*a02)*inv;
    n.m[5] = -(a00*a12 - a10*a02)*inv;
    n.m[6] =  (a10*a21 - a20*a11)*inv;   // col2
    n.m[7] = -(a00*a21 - a20*a01)*inv;
    n.m[8] =  (a00*a11 - a10*a01)*inv;
    return n;
}

// ===========================================================================
// Virtual camera (same model as Project 9): position + yaw/pitch/roll (degrees).
//   cameraWorld = Translate(eye) * Ry(yaw) * Rx(pitch) * Rz(roll)
//   view        = transpose(rotation) * Translate(-eye)
// viewRot() returns the rotation-only view used to draw the infinitely-far sky.
// ===========================================================================
struct Camera {
    Vec3  eye; float yaw, pitch, roll;
    void reset(){ eye=Vec3(0.0f,3.0f,12.0f); yaw=0.0f; pitch=-8.0f; roll=0.0f; }
    Mat4 rotation() const { return mul(mul(rotY(yaw), rotX(pitch)), rotZ(roll)); }
    Mat4 view() const {
        Mat4 invR = transpose(rotation());
        Mat4 invT = translate(-eye.x,-eye.y,-eye.z);
        return mul(invR, invT);
    }
    Mat4 viewRot() const { return transpose(rotation()); }   // no translation
};
static Camera gCam;

// ===========================================================================
// Geometry. Interleaved layout, 11 floats per vertex:
//   [ posX posY posZ  nX nY nZ  u v  tanX tanY tanZ ]
// matching the attribute locations in the vertex shaders (0 pos, 1 normal,
// 2 uv, 3 tangent). The tangent is the surface's +U direction; it is required
// for the tangent-space (parallax / bump) shaders.
// ===========================================================================
static void pushVert(std::vector<float>& v,
                     float px,float py,float pz, float nx,float ny,float nz,
                     float u,float w, float tx,float ty,float tz){
    v.push_back(px); v.push_back(py); v.push_back(pz);
    v.push_back(nx); v.push_back(ny); v.push_back(nz);
    v.push_back(u);  v.push_back(w);
    v.push_back(tx); v.push_back(ty); v.push_back(tz);
}

static std::vector<float> makePlane(float half){
    std::vector<float> v;
    // Normal +y, tangent +x. UVs span 0..1 (unused by the ground shader).
    pushVert(v, -half,0,-half, 0,1,0, 0,0, 1,0,0);
    pushVert(v,  half,0,-half, 0,1,0, 1,0, 1,0,0);
    pushVert(v,  half,0, half, 0,1,0, 1,1, 1,0,0);
    pushVert(v, -half,0,-half, 0,1,0, 0,0, 1,0,0);
    pushVert(v,  half,0, half, 0,1,0, 1,1, 1,0,0);
    pushVert(v, -half,0, half, 0,1,0, 0,1, 1,0,0);
    return v;
}

// Unit cube, side 1. Each face gets per-face UVs (0..1) and a tangent equal to
// the normalized +U edge, so the brick height/diffuse maps lie flat on the face.
static std::vector<float> makeCube(){
    std::vector<float> v;
    struct Face { Vec3 n,a,b,c,d; };
    const float h=0.5f;
    Face faces[6] = {
        {{ 0, 0, 1}, {-h,-h, h},{ h,-h, h},{ h, h, h},{-h, h, h}}, // front
        {{ 0, 0,-1}, { h,-h,-h},{-h,-h,-h},{-h, h,-h},{ h, h,-h}}, // back
        {{-1, 0, 0}, {-h,-h,-h},{-h,-h, h},{-h, h, h},{-h, h,-h}}, // left
        {{ 1, 0, 0}, { h,-h, h},{ h,-h,-h},{ h, h,-h},{ h, h, h}}, // right
        {{ 0, 1, 0}, {-h, h, h},{ h, h, h},{ h, h,-h},{-h, h,-h}}, // top
        {{ 0,-1, 0}, {-h,-h,-h},{ h,-h,-h},{ h,-h, h},{-h,-h, h}}, // bottom
    };
    for (int f=0; f<6; ++f){
        Face& F=faces[f];
        // Tangent = +U direction along edge a->b.
        Vec3 t(F.b.x-F.a.x, F.b.y-F.a.y, F.b.z-F.a.z);
        float tl=sqrtf(t.x*t.x+t.y*t.y+t.z*t.z); t.x/=tl; t.y/=tl; t.z/=tl;
        pushVert(v, F.a.x,F.a.y,F.a.z, F.n.x,F.n.y,F.n.z, 0,0, t.x,t.y,t.z);
        pushVert(v, F.b.x,F.b.y,F.b.z, F.n.x,F.n.y,F.n.z, 1,0, t.x,t.y,t.z);
        pushVert(v, F.c.x,F.c.y,F.c.z, F.n.x,F.n.y,F.n.z, 1,1, t.x,t.y,t.z);
        pushVert(v, F.a.x,F.a.y,F.a.z, F.n.x,F.n.y,F.n.z, 0,0, t.x,t.y,t.z);
        pushVert(v, F.c.x,F.c.y,F.c.z, F.n.x,F.n.y,F.n.z, 1,1, t.x,t.y,t.z);
        pushVert(v, F.d.x,F.d.y,F.d.z, F.n.x,F.n.y,F.n.z, 0,1, t.x,t.y,t.z);
    }
    return v;
}

// UV sphere radius 1. Normal == position. Tangent = d(pos)/d(longitude).
static std::vector<float> makeSphere(int stacks, int sectors){
    const float PI=3.14159265359f;
    int n=(stacks+1)*(sectors+1);
    std::vector<Vec3> pos(n), tan(n);
    std::vector<float> us(n), vs(n);
    int idx=0;
    for (int i=0;i<=stacks;++i){
        float lat=PI*(float)i/stacks; float y=cosf(lat), r=sinf(lat);
        for (int j=0;j<=sectors;++j){
            float lon=2.0f*PI*(float)j/sectors;
            pos[idx]=Vec3(r*cosf(lon), y, r*sinf(lon));
            tan[idx]=Vec3(-sinf(lon), 0.0f, cosf(lon));   // +U (longitude) direction
            us[idx]=(float)j/sectors; vs[idx]=(float)i/stacks; ++idx;
        }
    }
    std::vector<float> v;
    auto at=[&](int i,int j){ return i*(sectors+1)+j; };
    auto emit=[&](int k){ pushVert(v, pos[k].x,pos[k].y,pos[k].z, pos[k].x,pos[k].y,pos[k].z,
                                    us[k],vs[k], tan[k].x,tan[k].y,tan[k].z); };
    for (int i=0;i<stacks;++i) for (int j=0;j<sectors;++j){
        int a=at(i,j), b=at(i+1,j), c=at(i+1,j+1), d=at(i,j+1);
        emit(a); emit(b); emit(c); emit(a); emit(c); emit(d);
    }
    return v;
}

// Cylinder radius 1, height 1 (y: -0.5..0.5). Side tangent = circumferential
// direction; cap tangent = +x. Side UV wraps around (u) and up the wall (v).
static std::vector<float> makeCylinder(int sectors){
    std::vector<float> v;
    const float PI=3.14159265359f; const float top=0.5f, bot=-0.5f;
    for (int j=0;j<sectors;++j){
        float a0=2.0f*PI*j/sectors, a1=2.0f*PI*(j+1)/sectors;
        float x0=cosf(a0),z0=sinf(a0), x1=cosf(a1),z1=sinf(a1);
        float u0=(float)j/sectors, u1=(float)(j+1)/sectors;
        Vec3 t0(-sinf(a0),0,cosf(a0)), t1(-sinf(a1),0,cosf(a1));
        // Side wall (radial normal).
        pushVert(v, x0,bot,z0, x0,0,z0, u0,0, t0.x,t0.y,t0.z);
        pushVert(v, x1,bot,z1, x1,0,z1, u1,0, t1.x,t1.y,t1.z);
        pushVert(v, x1,top,z1, x1,0,z1, u1,1, t1.x,t1.y,t1.z);
        pushVert(v, x0,bot,z0, x0,0,z0, u0,0, t0.x,t0.y,t0.z);
        pushVert(v, x1,top,z1, x1,0,z1, u1,1, t1.x,t1.y,t1.z);
        pushVert(v, x0,top,z0, x0,0,z0, u0,1, t0.x,t0.y,t0.z);
        // Top cap (fan).
        pushVert(v, 0,top,0, 0,1,0, 0.5f,0.5f, 1,0,0);
        pushVert(v, x0,top,z0, 0,1,0, 0,0, 1,0,0);
        pushVert(v, x1,top,z1, 0,1,0, 1,0, 1,0,0);
        // Bottom cap (fan, reversed).
        pushVert(v, 0,bot,0, 0,-1,0, 0.5f,0.5f, 1,0,0);
        pushVert(v, x1,bot,z1, 0,-1,0, 1,0, 1,0,0);
        pushVert(v, x0,bot,z0, 0,-1,0, 0,0, 1,0,0);
    }
    return v;
}

// ===========================================================================
// Drawable mesh (VAO/VBO + vertex count), 11-float stride.
// ===========================================================================
struct Mesh {
    GLuint vao=0, vbo=0; GLsizei count=0;
    void upload(const std::vector<float>& data){
        count=(GLsizei)(data.size()/11);
        glGenVertexArrays(1,&vao); glGenBuffers(1,&vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER, data.size()*sizeof(float), data.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,11*sizeof(float),(void*)0);                 glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,11*sizeof(float),(void*)(3*sizeof(float)));  glEnableVertexAttribArray(1);
        glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,11*sizeof(float),(void*)(6*sizeof(float)));  glEnableVertexAttribArray(2);
        glVertexAttribPointer(3,3,GL_FLOAT,GL_FALSE,11*sizeof(float),(void*)(8*sizeof(float)));  glEnableVertexAttribArray(3);
        glBindVertexArray(0);
    }
    void draw() const { glBindVertexArray(vao); glDrawArrays(GL_TRIANGLES,0,count); glBindVertexArray(0); }
};

// ===========================================================================
// Texture loading (stb_image). 2D maps are flipped to OpenGL's bottom-left
// origin; cube-map faces are NOT flipped (cube maps use a top-left per-face
// convention). Mipmaps + anisotropy-free trilinear filtering keep the brick
// legible at distance.
// ===========================================================================
static GLuint loadTexture2D(const char* path){
    stbi_set_flip_vertically_on_load(true);
    int w,h,c; unsigned char* d=stbi_load(path,&w,&h,&c,0);
    if (!d){ fprintf(stderr,"ERROR: texture not loaded: %s\n",path); return 0; }
    GLenum fmt = (c==1)?GL_RED : (c==3)?GL_RGB : GL_RGBA;
    GLuint tex; glGenTextures(1,&tex); glBindTexture(GL_TEXTURE_2D,tex);
    glTexImage2D(GL_TEXTURE_2D,0,(GLint)fmt,w,h,0,fmt,GL_UNSIGNED_BYTE,d);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    stbi_image_free(d);
    return tex;
}

// Faces in OpenGL order: +X, -X, +Y, -Y, +Z, -Z.
static GLuint loadCubemap(const std::vector<std::string>& faces){
    stbi_set_flip_vertically_on_load(false);
    GLuint tex; glGenTextures(1,&tex); glBindTexture(GL_TEXTURE_CUBE_MAP,tex);
    for (unsigned i=0;i<faces.size();++i){
        int w,h,c; unsigned char* d=stbi_load(faces[i].c_str(),&w,&h,&c,0);
        if (!d){ fprintf(stderr,"ERROR: cubemap face not loaded: %s\n",faces[i].c_str()); continue; }
        GLenum fmt=(c==3)?GL_RGB:GL_RGBA;
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+i,0,(GLint)fmt,w,h,0,fmt,GL_UNSIGNED_BYTE,d);
        stbi_image_free(d);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
    return tex;
}

// Unit cube (position only) for the skybox.
static GLuint makeSkyboxVAO(){
    float v[] = {
        -1,-1,-1,  1,-1,-1,  1, 1,-1,  1, 1,-1, -1, 1,-1, -1,-1,-1,
        -1,-1, 1, -1, 1, 1,  1, 1, 1,  1, 1, 1,  1,-1, 1, -1,-1, 1,
        -1, 1, 1, -1, 1,-1, -1,-1,-1, -1,-1,-1, -1,-1, 1, -1, 1, 1,
         1, 1, 1,  1,-1, 1,  1,-1,-1,  1,-1,-1,  1, 1,-1,  1, 1, 1,
        -1,-1,-1,  1,-1,-1,  1,-1, 1,  1,-1, 1, -1,-1, 1, -1,-1,-1,
        -1, 1,-1,  1, 1,-1,  1, 1, 1,  1, 1, 1, -1, 1, 1, -1, 1,-1 };
    GLuint vao,vbo; glGenVertexArrays(1,&vao); glGenBuffers(1,&vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,sizeof(v),v,GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),(void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    return vao;
}

// ===========================================================================
// Globals (shaders, textures, meshes) shared by the interactive loop and the
// --tour / --shot renderers so every path draws exactly the same scene.
// ===========================================================================
static Mesh gPlane, gSphere, gCube, gCyl;
static GLuint gSkyVAO=0, gCubemap=0, gDiffuse=0, gHeight=0, gChecker=0;
static Shader *gSky=nullptr, *gEnv=nullptr, *gPar=nullptr, *gBump=nullptr, *gGround=nullptr;
static int gWinW=1000, gWinH=700;

static const Vec3 LIGHT(6.0f,10.0f,8.0f);

static void framebuffer_size_callback(GLFWwindow*,int w,int h){ gWinW=w; gWinH=(h>0?h:1); glViewport(0,0,w,h); }

// Keyboard controls (same table as the resource guide / Project 9).
static void key_callback(GLFWwindow* window,int key,int,int action,int mods){
    if (action!=GLFW_PRESS && action!=GLFW_REPEAT) return;
    bool shift=(mods&GLFW_MOD_SHIFT)!=0, ctrl=(mods&GLFW_MOD_CONTROL)!=0;
    switch(key){
        case GLFW_KEY_RIGHT: if(ctrl) gCam.yaw+=2.0f;   else gCam.eye.x+=1.0f; break;
        case GLFW_KEY_LEFT:  if(ctrl) gCam.yaw-=2.0f;   else gCam.eye.x-=1.0f; break;
        case GLFW_KEY_UP:    if(ctrl) gCam.pitch-=2.0f; else if(shift) gCam.eye.z+=1.0f; else gCam.eye.y+=1.0f; break;
        case GLFW_KEY_DOWN:  if(ctrl) gCam.pitch+=2.0f; else if(shift) gCam.eye.z-=1.0f; else gCam.eye.y-=1.0f; break;
        case GLFW_KEY_COMMA:  gCam.roll+=2.0f; break;   // '<'
        case GLFW_KEY_PERIOD: gCam.roll-=2.0f; break;   // '>'
        case GLFW_KEY_R:      gCam.reset();    break;
        case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window,GLFW_TRUE); break;
    }
}

// ---------------------------------------------------------------------------
// Draw the whole scene once from the current camera pose.
// ---------------------------------------------------------------------------
static void renderScene(){
    glClearColor(0.53f,0.70f,0.86f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    Mat4 proj = perspective(45.0f,(float)gWinW/(float)gWinH,0.1f,200.0f);
    Mat4 view = gCam.view();

    // --- Skybox (background): rotation-only view, depth = far plane. --------
    glDepthFunc(GL_LEQUAL);
    gSky->Use();
    Mat4 viewRot = gCam.viewRot();
    gSky->setMat4("projection",proj.m);
    gSky->setMat4("view",viewRot.m);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP,gCubemap);
    gSky->setInt("envMap",0);
    glBindVertexArray(gSkyVAO); glDrawArrays(GL_TRIANGLES,0,36); glBindVertexArray(0);
    glDepthFunc(GL_LESS);

    // --- Ground checkerboard ----------------------------------------------
    gGround->Use();
    gGround->setMat4("projection",proj.m); gGround->setMat4("view",view.m);
    gGround->setMat4("model",identity().m);
    gGround->setVec3("lightPos",LIGHT.x,LIGHT.y,LIGHT.z);
    gGround->setVec3("viewPos",gCam.eye.x,gCam.eye.y,gCam.eye.z);
    gGround->setFloat("uvRepeat",10.0f);     // 2x2 tile x10 -> 4-unit squares over the 80-unit plane
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,gChecker); gGround->setInt("checkerMap",0);
    gPlane.draw();

    // --- Sphere: environment (cube) mapping --------------------------------
    {
        Mat4 model = mul(translate(-4.0f,1.3f,0.0f), scale(1.3f,1.3f,1.3f));
        Mat3 nm = normalMatrix(model);
        gEnv->Use();
        gEnv->setMat4("projection",proj.m); gEnv->setMat4("view",view.m);
        gEnv->setMat4("model",model.m); gEnv->setMat3("normalMatrix",nm.m);
        gEnv->setVec3("viewPos",gCam.eye.x,gCam.eye.y,gCam.eye.z);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_CUBE_MAP,gCubemap);
        gEnv->setInt("envMap",0);
        gSphere.draw();
    }

    // --- Cube: parallax (occlusion) mapping --------------------------------
    {
        Mat4 model = mul(translate(0.0f,1.1f,0.0f), scale(2.0f,2.0f,2.0f));
        Mat3 nm = normalMatrix(model);
        gPar->Use();
        gPar->setMat4("projection",proj.m); gPar->setMat4("view",view.m);
        gPar->setMat4("model",model.m); gPar->setMat3("normalMatrix",nm.m);
        gPar->setVec3("lightPos",LIGHT.x,LIGHT.y,LIGHT.z);
        gPar->setVec3("viewPos",gCam.eye.x,gCam.eye.y,gCam.eye.z);
        gPar->setFloat("heightScale",0.06f);
        gPar->setFloat("uvRepeat",1.0f);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,gDiffuse); gPar->setInt("diffuseMap",0);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,gHeight);  gPar->setInt("heightMap",1);
        gCube.draw();
    }

    // --- Cylinder: bump mapping -------------------------------------------
    {
        Mat4 model = mul(translate(4.0f,1.0f,0.0f), scale(0.9f,2.0f,0.9f));
        Mat3 nm = normalMatrix(model);
        gBump->Use();
        gBump->setMat4("projection",proj.m); gBump->setMat4("view",view.m);
        gBump->setMat4("model",model.m); gBump->setMat3("normalMatrix",nm.m);
        gBump->setVec3("lightPos",LIGHT.x,LIGHT.y,LIGHT.z);
        gBump->setVec3("viewPos",gCam.eye.x,gCam.eye.y,gCam.eye.z);
        gBump->setFloat("bumpStrength",6.0f);
        gBump->setFloat("uvRepeat",3.0f);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,gDiffuse); gBump->setInt("diffuseMap",0);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,gHeight);  gBump->setInt("heightMap",1);
        gCyl.draw();
    }
}

// ---------------------------------------------------------------------------
// Save one PNG screenshot of the current frame (flipped to top-left origin).
// ---------------------------------------------------------------------------
static void saveScreenshot(GLFWwindow* window, const char* path){
    int w,h; glfwGetFramebufferSize(window,&w,&h);
    gWinW=w; gWinH=h;
    renderScene();
    std::vector<unsigned char> buf((size_t)w*h*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,buf.data());
    // flip rows (OpenGL origin is bottom-left; PNG wants top-left).
    std::vector<unsigned char> flip((size_t)w*h*3);
    for (int y=0;y<h;++y) memcpy(&flip[(size_t)(h-1-y)*w*3], &buf[(size_t)y*w*3], (size_t)w*3);
    glfwSwapBuffers(window); glfwPollEvents();
    stbi_write_png(path,w,h,3,flip.data(),w*3);
    printf("Screenshot written: %s (%dx%d)\n",path,w,h);
}

// Four labelled screenshots: overview + one close-up per effect.
static int runShots(GLFWwindow* window){
    gCam.reset();                                        saveScreenshot(window,"screenshots/overview.png");
    gCam.eye=Vec3(-4.0f,1.6f,4.5f); gCam.yaw=0; gCam.pitch=0; gCam.roll=0; saveScreenshot(window,"screenshots/sphere_envmap.png");
    gCam.eye=Vec3( 0.0f,1.4f,5.0f);                      saveScreenshot(window,"screenshots/cube_parallax.png");
    gCam.eye=Vec3( 4.0f,1.4f,5.0f);                      saveScreenshot(window,"screenshots/cylinder_bump.png");
    gCam.reset();
    return EXIT_SUCCESS;
}

// ===========================================================================
// --tour: automated eased camera fly-through recorded to mp4 via ffmpeg.
// (Same gesture engine as Project 9; each gesture eases, then holds.)
// ===========================================================================
struct Gesture { float dx,dy,dz, dyaw,dpitch,droll, dur,pause; bool reset; };

static int runTour(GLFWwindow* window, const char* outPath){
    const int fps=30;
    int fbW,fbH; glfwGetFramebufferSize(window,&fbW,&fbH); gWinW=fbW; gWinH=fbH;

    std::vector<Gesture> script = {
        {  0,0,0,   0,0,0,   0.0f,0.8f, false },
        {  4,0,0,   0,0,0,   1.3f,0.7f, false },
        { -8,0,0,   0,0,0,   1.9f,0.7f, false },
        {  4,0,0,   0,0,0,   1.2f,0.7f, false },
        {  0,3,0,   0,0,0,   1.1f,0.6f, false },
        {  0,-4,0,  0,0,0,   1.2f,0.6f, false },
        {  0,1,0,   0,0,0,   0.6f,0.8f, false },
        {  0,0,-6,  0,0,0,   1.6f,0.9f, false },   // dolly in to read the relief
        {  0,0,6,   0,0,0,   1.6f,0.8f, false },
        {  0,0,0,   16,0,0,  1.2f,0.5f, false },
        {  0,0,0,  -32,0,0,  2.0f,0.5f, false },
        {  0,0,0,   16,0,0,  1.2f,0.8f, false },
        {  0,0,0,   0,10,0,  1.1f,0.5f, false },
        {  0,0,0,   0,-16,0, 1.3f,0.5f, false },
        {  0,0,0,   0,6,0,   0.8f,0.8f, false },
        {  0,0,0,   0,0,12,  1.1f,0.4f, false },
        {  0,0,0,   0,0,-24, 1.7f,0.4f, false },
        {  0,0,0,   0,0,12,  1.1f,0.9f, false },
        {  0,0,0,   0,0,0,   0.0f,1.2f, true  },
        {  0,0,-6,  0,0,0,   1.9f,0.6f, false },
        {  0,0,0,  -5,0,0,   0.7f,0.3f, false },
        {  0,0,0,   5,0,0,   0.7f,0.9f, false },
    };

    char cmd[1024];
    std::snprintf(cmd,sizeof(cmd),
        "ffmpeg -y -f rawvideo -pixel_format rgb24 -video_size %dx%d -framerate %d "
        "-i - -vf vflip -c:v libx264 -pix_fmt yuv420p -crf 18 -movflags +faststart \"%s\"",
        fbW,fbH,fps,outPath);
    FILE* pipe=popen(cmd,"w");
    if (!pipe){ fprintf(stderr,"ERROR: cannot start ffmpeg\n"); return EXIT_FAILURE; }

    std::vector<unsigned char> buf((size_t)fbW*fbH*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    int total=0;
    auto emit=[&](){ renderScene(); glReadPixels(0,0,fbW,fbH,GL_RGB,GL_UNSIGNED_BYTE,buf.data());
                     fwrite(buf.data(),1,buf.size(),pipe); glfwSwapBuffers(window); glfwPollEvents(); ++total; };

    for (const Gesture& g : script){
        if (g.reset){ gCam.reset(); }
        else {
            Vec3 e0=gCam.eye; float y0=gCam.yaw,p0=gCam.pitch,r0=gCam.roll;
            int steps=(int)(g.dur*fps);
            for (int f=1;f<=steps;++f){
                float x=(float)f/steps;
                float s=x*x*x*(x*(x*6.0f-15.0f)+10.0f);   // smootherstep
                gCam.eye=Vec3(e0.x+g.dx*s, e0.y+g.dy*s, e0.z+g.dz*s);
                gCam.yaw=y0+g.dyaw*s; gCam.pitch=p0+g.dpitch*s; gCam.roll=r0+g.droll*s;
                emit();
            }
        }
        int hold=(int)(g.pause*fps); for (int f=0;f<hold;++f) emit();
    }
    pclose(pipe);
    printf("Tour video written to %s (%d frames, %.1fs @ %dfps, %dx%d)\n",
           outPath,total,(float)total/fps,fps,fbW,fbH);
    return EXIT_SUCCESS;
}

int main(int argc,char** argv){
    if (!glfwInit()){ fprintf(stderr,"ERROR: glfwInit failed\n"); return EXIT_FAILURE; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);

    GLFWwindow* window=glfwCreateWindow(gWinW,gWinH,
        "CST-310 Project 10 - Advanced Shaders 2",NULL,NULL);
    if (!window){ fprintf(stderr,"ERROR: window creation failed\n"); glfwTerminate(); return EXIT_FAILURE; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window,framebuffer_size_callback);
    glfwSetKeyCallback(window,key_callback);

    glewExperimental=GL_TRUE;
    if (glewInit()!=GLEW_OK){ fprintf(stderr,"ERROR: glewInit failed\n"); return EXIT_FAILURE; }
    int fbW,fbH; glfwGetFramebufferSize(window,&fbW,&fbH); glViewport(0,0,fbW,fbH);
    glEnable(GL_DEPTH_TEST);

    // Shaders (loaded from disk relative to the project root).
    Shader sky  ("shaders/skybox.vs",  "shaders/skybox.frag");
    Shader env  ("shaders/envmap.vs",  "shaders/envmap.frag");
    Shader par  ("shaders/parallax.vs","shaders/parallax.frag");
    Shader bump ("shaders/bump.vs",    "shaders/bump.frag");
    Shader grnd ("shaders/ground.vs",  "shaders/ground.frag");
    gSky=&sky; gEnv=&env; gPar=&par; gBump=&bump; gGround=&grnd;

    // Geometry.
    gPlane.upload(makePlane(40.0f));
    gSphere.upload(makeSphere(48,64));
    gCube.upload(makeCube());
    gCyl.upload(makeCylinder(64));
    gSkyVAO=makeSkyboxVAO();

    // Textures.
    gDiffuse=loadTexture2D("textures/diffuse.jpg");   // Bump-Picture.jpg (colour brick)
    gHeight =loadTexture2D("textures/height.jpg");    // Bump-Map.jpg     (grayscale relief)
    gChecker=loadTexture2D("textures/checker.png");   // checkerboard ground texture
    gCubemap=loadCubemap({
        "textures/cubemap/posx.png","textures/cubemap/negx.png",
        "textures/cubemap/posy.png","textures/cubemap/negy.png",
        "textures/cubemap/posz.png","textures/cubemap/negz.png" });

    gCam.reset();

    if (argc>1 && std::strcmp(argv[1],"--tour")==0){
        const char* out=(argc>2)?argv[2]:"project10_tour.mp4";
        int rc=runTour(window,out); glfwTerminate(); return rc;
    }
    if (argc>1 && std::strcmp(argv[1],"--shot")==0){
        int rc=runShots(window); glfwTerminate(); return rc;
    }

    printf("CST-310 Project 10 - Advanced Shaders 2\n");
    printf("Sphere: environment/cube mapping | Cube: parallax mapping | Cylinder: bump mapping\n");
    printf("Controls: arrows slide X/Y; Shift+Up/Down slide Z; Ctrl+arrows pitch/yaw;\n");
    printf("          '<' '>' roll; 'r' reset; Esc quit.\n");

    while (!glfwWindowShouldClose(window)){
        glfwPollEvents();
        renderScene();
        glfwSwapBuffers(window);
    }
    glfwTerminate();
    return 0;
}

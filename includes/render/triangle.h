#ifndef SPINE2DUMP_RENDER_TRIANGLE_H
#define SPINE2DUMP_RENDER_TRIANGLE_H

typedef struct RasterTransform {
    float min_x;
    float min_y;
    float scale;
} RasterTransform;

typedef struct RasterTriangle {
    int a;
    int b;
    int c;
} RasterTriangle;

enum {
    BLEND_NORMAL = 0,
    BLEND_ADDITIVE = 1,
    BLEND_MULTIPLY = 2,
    BLEND_SCREEN = 3,
    BLEND_COUNT = 4,
};

typedef struct RasterShade {
    float color[4];
    int blend_mode;
} RasterShade;

typedef struct DrawTriangle {
    int page_index;
    const float* vertices;
    const float* uvs;
    RasterTriangle triangle;
    RasterTransform transform;
    RasterShade shade;
} DrawTriangle;

#endif

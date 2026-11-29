#include "foundry.h"

typedef struct {
    bool paint_mode;   /* PAINT mode: the selected object's selected material is two-sided */
    uint16_t selected;
    size_t material;
} PaintConfig;

static bool face_double_sided(const Object *object,size_t face,const PaintConfig *config) {
    if (!config->paint_mode) return false;
    return object->materials.faces[face].material==config->material;
}

static Color face_color(const Object *object,size_t face,unsigned side,Vec outward,Mode mode) {
    if (mode==NORMAL) return encode_normal(outward);
    const FacePaint *state=&object->paint.faces[face];
    Color base=object->color;
    if (side ? state->back : state->front) base=side ? state->back_color : state->front_color;
    return shade(base,outward);
}

static void draw_face(Frame *frame,const Object *object,size_t face_index,Camera camera,Mode mode,uint16_t id,const PaintConfig *config) {
    Triangle world=object_face(object,object->mesh.faces[face_index]);
    Vec outward=face_normal(world);
    bool front_facing=dot(outward,subtract(camera.eye,world.v[0]))>0;
    bool double_sided=face_double_sided(object,face_index,config);
    const FacePaint *state=&object->paint.faces[face_index];
    /*
     * Source back faces are culled in ordinary Lit, except a back face that was
     * painted on its back side stays visible so its coat can occlude and be selected.
     * In paint mode the selected material is drawn on both sides instead.
     */
    if (!front_facing && !double_sided && !state->back) return;
    unsigned side=front_facing ? 0u : FACE_SIDE_BACK;
    /* The displayed side is lit along its own outward normal (back normal flipped). */
    Vec lit_normal=front_facing ? outward : scale(outward,-1);
    Color color=face_color(object,face_index,side,lit_normal,mode);
    Triangle view;
    for (int j=0;j<3;j++) view.v[j]=camera_space(camera,world.v[j]);
    Vec polygon[4];
    size_t count=clip_near(view,camera.near,polygon);
    if (count<3) return;
    /* Near clipping never changes which source face/side the fragments belong to. */
    uint32_t slot=pack_slot(face_index,side);
    PixelVertex origin=project(frame,camera,polygon[0]);
    for (size_t j=1;j+1<count;j++) {
        PixelVertex tri[3]={origin,project(frame,camera,polygon[j]),project(frame,camera,polygon[j+1])};
        rasterize(frame,tri,color,id,slot);
    }
}

static void draw_object(Frame *frame,const Scene *scene,size_t object_index,Camera camera,Mode mode,const PaintConfig *config) {
    const Object *object=&scene->objects[object_index];
    PaintConfig local=*config;
    /* Only the selected object loses culling, and only for the chosen material. */
    if (config->paint_mode && config->selected!=object_index+1) local.paint_mode=false;
    uint16_t id=(uint16_t)(object_index+1);
    for (size_t i=0;i<object->mesh.count;i++) draw_face(frame,object,i,camera,mode,id,&local);
}

static void render_scene(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected,const PaintConfig *config) {
    frame_clear(frame);
    for (size_t i=0;i<scene->count;i++) draw_object(frame,scene,i,camera,mode,config);
    if (mode==DEPTH) frame_grayscale(frame);
    highlight(frame,selected);
}

void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected) {
    PaintConfig config={.paint_mode=false,.selected=selected};
    render_scene(frame,scene,camera,mode,selected,&config);
}

void render_paint(Frame *frame,const Scene *scene,Camera camera,uint16_t selected,size_t material) {
    PaintConfig config={.paint_mode=true,.selected=selected,.material=material};
    render_scene(frame,scene,camera,BEAUTY,selected,&config);
}

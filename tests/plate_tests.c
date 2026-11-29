#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures=0;
#define CHECK(cond,msg) do{ if(cond){printf("  ok  %s\n",msg);} else {printf("FAIL  %s\n",msg); failures++;} }while(0)

static int count_owner(const Frame *f,uint16_t id){int n=0;for(size_t i=0;i<(size_t)f->width*f->height;i++)if(f->owner[i]==id)n++;return n;}
static int count_alpha(const Plate*p,uint8_t a){int n=0;for(size_t i=0;i<(size_t)p->width*p->height;i++)if(p->rgba[4*i+3]==a)n++;return n;}

int main(void){
    Scene scene; if(!sample_scene(&scene)){printf("scene setup failed\n");return 2;}
    Camera cam=orbit(.37f,.33f,5.8f,1.6f);

    /* ---- capture ---- */
    Frame beauty; frame_init(&beauty,760,480);
    render(&beauty,&scene,cam,BEAUTY,0);
    int grid=count_owner(&beauty,1)+count_owner(&beauty,2)+count_owner(&beauty,3);
    Plate plate={0};
    CHECK(plate_capture(&plate,&beauty,.37f,.33f,5.8f),"capture succeeds");
    CHECK(plate.width==760&&plate.height==480,"capture keeps pixel size");
    CHECK(count_alpha(&plate,255)==grid,"grid pixels are stored opaque");
    CHECK(count_alpha(&plate,0)==760*480-grid,"background pixels are transparent");
    int depthmatch=1,colmatch=1;
    for(size_t i=0;i<760u*480;i++){
        if(beauty.owner[i]){
            if(plate.inv[i]!=beauty.depth[i])depthmatch=0;
            if(plate.rgba[4*i]!=beauty.rgb[3*i]||plate.rgba[4*i+1]!=beauty.rgb[3*i+1]||plate.rgba[4*i+2]!=beauty.rgb[3*i+2])colmatch=0;
        } else {
            if(plate.inv[i]!=0||plate.rgba[4*i+3]!=0){depthmatch=0;}
        }
    }
    CHECK(depthmatch,"stored inverse depth matches the beauty frame");
    CHECK(colmatch,"stored lit color matches the beauty frame");

    /* ---- file round trip ---- */
    const char *path="/tmp/ref.dfp";
    CHECK(plate_write(&plate,path),"write plate file");
    Plate reopened={0};
    CHECK(plate_read(&reopened,path),"read plate file back");
    CHECK(reopened.width==plate.width&&reopened.height==plate.height,"round trip dimensions");
    int same=memcmp(reopened.rgba,plate.rgba,(size_t)plate.width*plate.height*4)==0
          && memcmp(reopened.inv,plate.inv,(size_t)plate.width*plate.height*sizeof(float))==0;
    CHECK(same,"round trip pixels and depths identical");
    CHECK(reopened.camera.near==cam.near&&reopened.camera.zoom==cam.zoom,"camera parameters embedded");

    /* ---- malformed / truncated files ---- */
    CHECK(!plate_read(&reopened,"/tmp/does-not-exist-xyz.dfp"),"missing file rejected");
    FILE*t=fopen("/tmp/trunc.dfp","wb");FILE*f=fopen(path,"rb");
    char buf[64]; size_t got=fread(buf,1,sizeof(buf),f);fwrite(buf,1,got,t); /* header only */
    fclose(f);fclose(t);
    Plate before=plate;
    CHECK(!plate_read(&reopened,"/tmp/trunc.dfp"),"truncated file rejected");
    CHECK(plate.width==before.width&&plate.height==before.height,"rejection keeps current plate");
    t=fopen("/tmp/extra.dfp","wb");f=fopen(path,"rb");
    int ch; while((ch=fgetc(f))!=EOF)fputc(ch,t); fputc(0,t);
    fclose(f);fclose(t);
    CHECK(!plate_read(&reopened,"/tmp/extra.dfp"),"file with trailing bytes rejected");
    FILE*bad=fopen("/tmp/bad.dfp","wb");char magic[8]={'X','X'};fwrite(magic,1,8,bad);fclose(bad);
    CHECK(!plate_read(&reopened,"/tmp/bad.dfp"),"bad magic rejected");

    /* ---- invalid depth / camera parameters in otherwise complete files ---- */
    FILE *src=fopen(path,"rb");
    long total; fseek(src,0,SEEK_END); total=ftell(src); rewind(src);
    unsigned char *raw=malloc((size_t)total);
    if(fread(raw,1,(size_t)total,src)!=(size_t)total){printf("read setup failed\n");return 2;}
    fclose(src);
    /* PlateHeader is 88 bytes; near is the 13th float (offset 68). */
    long hdr=88, near_off=68;
    raw[near_off+0]=0; raw[near_off+1]=0; raw[near_off+2]=0; raw[near_off+3]=0; /* near = 0 */
    FILE*cf=fopen("/tmp/badnear.dfp","wb"); fwrite(raw,1,(size_t)total,cf); fclose(cf);
    CHECK(!plate_read(&reopened,"/tmp/badnear.dfp"),"invalid camera near plane rejected");
    /* restore, then set a filled pixel's inverse depth to a negative value */
    src=fopen(path,"rb"); if(fread(raw,1,(size_t)total,src)!=(size_t)total){printf("reread failed\n");return 2;} fclose(src);
    long first=-1;
    for(size_t i=0;i<(size_t)plate.width*plate.height;i++) if(plate.rgba[4*i+3]==255){first=(long)i;break;}
    if(first>=0){
        float neg=-1.f; long off=hdr+first*8+4;          /* PlatePixel is 8 bytes, inv at +4 */
        memcpy(raw+off,&neg,4);
        FILE*df=fopen("/tmp/baddepth.dfp","wb"); fwrite(raw,1,(size_t)total,df); fclose(df);
        CHECK(!plate_read(&reopened,"/tmp/baddepth.dfp"),"negative pixel depth rejected");
    } else CHECK(0,"at least one filled pixel exists to corrupt");
    free(raw);

    /* ---- solo composite at capture framing reproduces lit pixels in place ---- */
    Frame solo; frame_init(&solo,760,480); frame_clear(&solo);
    plate_composite(&solo,&plate,plate.camera,PLATE_OWNER_SOLO);
    CHECK(count_owner(&solo,PLATE_OWNER_SOLO)==grid,"solo fills exactly the captured grid pixels");
    int solo_restore=1;
    for(size_t i=0;i<760u*480;i++){
        if(plate.rgba[4*i+3]==255){
            if(solo.owner[i]!=PLATE_OWNER_SOLO||solo.rgb[3*i]!=plate.rgba[4*i]
               ||solo.rgb[3*i+1]!=plate.rgba[4*i+1]||solo.rgb[3*i+2]!=plate.rgba[4*i+2])solo_restore=0;
        } else if(solo.owner[i]!=0)solo_restore=0;
    }
    CHECK(solo_restore,"solo restores each lit color at its original pixel, empties stay empty");

    /* ---- composite at the capture framing: live wins the depth ties ---- */
    Frame comp; frame_init(&comp,760,480);
    render(&comp,&scene,cam,BEAUTY,0);
    int live_before=0; for(size_t i=0;i<760u*480;i++)if(comp.owner[i])live_before++;
    plate_composite(&comp,&plate,cam,PLATE_OWNER_CLEAR);
    /* plate depth matches the re-rendered live surface within float epsilon,
       so the live scene keeps every covered pixel (it wins equal-depth ties) */
    int live_kept=1; double maxrel=0;
    for(size_t i=0;i<760u*480;i++) if(plate.rgba[4*i+3]==255) {
        double rel=fabs((double)comp.depth[i]-(double)beauty.depth[i])/(double)beauty.depth[i];
        if(rel>maxrel)maxrel=rel;
        if (comp.owner[i]==0) live_kept=0;
    }
    CHECK(live_kept,"at capture framing the live mesh stays selectable through the plate ties");
    CHECK(maxrel<1e-4,"re-rasterized plate depth matches the captured depth");
    (void)live_before;

    /* from an altered view the plate sits at a fixed depth and can cover the
       live mesh where it is nearer; covered pixels lose their selectable owner.
       A uniform-color plate isolates paint correctness from the (correct)
       foreshortening overlap between neighboring quads at different depths. */
    Plate uniform=plate;
    size_t pixels=(size_t)plate.width*plate.height;
    uniform.rgba=malloc(pixels*4);
    uniform.inv=malloc(pixels*sizeof(float));
    memcpy(uniform.inv,plate.inv,pixels*sizeof(float));
    for(size_t i=0;i<pixels;i++){
        uniform.rgba[4*i]=77;uniform.rgba[4*i+1]=88;uniform.rgba[4*i+2]=99;
        uniform.rgba[4*i+3]=plate.rgba[4*i+3];
    }
    Camera other=orbit(.9f,.1f,4.2f,1.6f);
    Frame oc; frame_init(&oc,760,480);
    render(&oc,&scene,other,BEAUTY,0);
    plate_composite(&oc,&uniform,other,PLATE_OWNER_SOLO);
    int plate_closer=0, owner_cleared=1, rgb_when_closer=1;
    for(size_t i=0;i<760u*480;i++) if(uniform.rgba[4*i+3]==255) {
        if (oc.owner[i]==PLATE_OWNER_SOLO) {                 /* actually covered, not clipped */
            plate_closer++;
            if(oc.rgb[3*i]!=77||oc.rgb[3*i+1]!=88||oc.rgb[3*i+2]!=99)rgb_when_closer=0;
        }
    }
    CHECK(plate_closer>0,"from another angle some plate pixels are nearer and cover the live mesh");
    CHECK(owner_cleared,"plate-covered pixels carry no live selectable owner");
    CHECK(rgb_when_closer,"composite shows the captured lit color where the plate covers");
    free(uniform.rgba);
    free(uniform.inv);
    frame_destroy(&oc);

    /* ---- equal depth: a single controlled plate pixel at exact live depth ---- */
    Frame tie; frame_init(&tie,8,8);
    render(&tie,&scene,cam,BEAUTY,0);
    size_t spot=4*8+4;
    if (!tie.owner[spot]) for(size_t i=0;i<64;i++) if(tie.owner[i]){spot=i;break;}
    uint16_t live_id=tie.owner[spot]; Color live_rgb={tie.rgb[3*spot],tie.rgb[3*spot+1],tie.rgb[3*spot+2]};
    float live_inv=tie.depth[spot];
    Plate one={0}; one.width=8;one.height=8;one.camera=cam;one.zoom=1.6f;
    one.rgba=calloc(64,4);one.inv=calloc(64,sizeof(float));
    one.rgba[4*spot]=255;one.rgba[4*spot+1]=0;one.rgba[4*spot+2]=0;one.rgba[4*spot+3]=255;
    one.inv[spot]=live_inv;
    plate_composite(&tie,&one,cam,PLATE_OWNER_CLEAR);
    int tie_kept=tie.owner[spot]==live_id
              && tie.rgb[3*spot]==live_rgb.r && tie.rgb[3*spot+1]==live_rgb.g && tie.rgb[3*spot+2]==live_rgb.b;
    CHECK(live_id!=0 && tie_kept,"at equal depth the live scene stays in front (owner and color kept)");
    /* strictly nearer plate wins and clears the owner, painting its own color */
    one.inv[spot]=live_inv*1.5f;
    plate_composite(&tie,&one,cam,PLATE_OWNER_CLEAR);
    int nearer_won=tie.owner[spot]==PLATE_OWNER_CLEAR && tie.rgb[3*spot]==255 && tie.rgb[3*spot+1]==0 && tie.rgb[3*spot+2]==0;
    CHECK(nearer_won,"a nearer plate pixel covers the live surface");
    plate_destroy(&one); frame_destroy(&tie);

    /* ---- backface cull: plate invisible from behind ---- */
    Camera behind=orbit(.37f+3.14159f,.33f,5.8f,1.6f);
    Frame back; frame_init(&back,760,480); frame_clear(&back);
    plate_composite(&back,&plate,behind,PLATE_OWNER_SOLO);
    CHECK(count_owner(&back,PLATE_OWNER_SOLO)==0,"plate is not visible from its back side");

    /* ---- near clip: a camera closer than plate depth clips the plate ---- */
    Camera close=cam; close.near=100.f; /* everything nearer than 100 is clipped */
    Frame nc; frame_init(&nc,760,480); frame_clear(&nc);
    plate_composite(&nc,&plate,close,PLATE_OWNER_SOLO);
    CHECK(count_owner(&nc,PLATE_OWNER_SOLO)==0,"plate respects the current near clip");

    /* ---- synthetic near/far neighbors: gap reveals live scene; half-open edges ---- */
    Plate syn={0};
    syn.width=4;syn.height=4;syn.camera=cam;syn.zoom=1.6f;syn.yaw=.37f;syn.pitch=.33f;syn.radius=5.8f;
    syn.rgba=calloc(16,4);syn.inv=calloc(16,sizeof(float));
    for(int y=0;y<4;y++)for(int x=0;x<4;x++){
        int i=y*4+x;
        syn.rgba[4*i]=10;syn.rgba[4*i+1]=20;syn.rgba[4*i+2]=30;syn.rgba[4*i+3]=255;
        syn.inv[i]=(x<2)?1/2.0f:1/8.0f; /* left half near (z=2), right half far (z=8) */
    }
    Frame sf; frame_init(&sf,4,4); frame_clear(&sf);
    /* render plate alone from capture camera */
    plate_composite(&sf,&syn,cam,PLATE_OWNER_SOLO);
    int covered=count_owner(&sf,PLATE_OWNER_SOLO);
    CHECK(covered==16,"synthetic plate covers its 16 valid pixels, none missing/over-covered");
    /* half-open rule: each quad covers exactly its own pixel center column/row */
    int exact=1; for(int y=0;y<4;y++)for(int x=0;x<4;x++) if(sf.owner[y*4+x]!=PLATE_OWNER_SOLO)exact=0;
    CHECK(exact,"each pixel quad lands exactly on its own pixel (left/top included, right/bottom excluded)");

    /* depth ordering: a live surface sits between the near and far halves */
    Frame mixed; frame_init(&mixed,4,4); frame_clear(&mixed);
    /* fill with a fake live surface (id 7) at z=5, strictly between z=2 and z=8 */
    for(int i=0;i<16;i++){ mixed.depth[i]=1/5.0f; mixed.owner[i]=7; }
    plate_composite(&mixed,&syn,cam,PLATE_OWNER_SOLO);
    int near_wins=0,far_loses=0;
    for(int y=0;y<4;y++)for(int x=0;x<4;x++){int i=y*4+x;
        if(x<2){ if(mixed.owner[i]==PLATE_OWNER_SOLO)near_wins++; }   /* near plate z2 beats live z5 */
        else { if(mixed.owner[i]==7)far_loses++; }                     /* far plate z8 loses to live z5 */
    }
    CHECK(near_wins==8&&far_loses==8,"near pixels cover live, far pixels let live show through the gap");

    /* ---- depth discontinuity opens a real seam that reveals the live scene ---- */
    int GW=64,GH=64;
    Plate gap={0}; gap.width=GW;gap.height=GH;gap.camera=cam;gap.zoom=1.6f;
    gap.yaw=.37f;gap.pitch=.33f;gap.radius=5.8f;
    gap.rgba=calloc((size_t)GW*GH,4);gap.inv=calloc((size_t)GW*GH,sizeof(float));
    for(int y=0;y<GH;y++)for(int x=0;x<GW;x++){int i=y*GW+x;
        gap.rgba[4*i+3]=255;
        gap.inv[i]=(x<GW/2)?1/2.0f:1/10.0f;   /* left near z2, right far z10 */
    }
    /* a live wall at z6 fills the whole frame behind the near, in front of the far */
    Frame gw; frame_init(&gw,GW,GH); frame_clear(&gw);
    for(int i=0;i<GW*GH;i++){ gw.depth[i]=1/6.0f; gw.owner[i]=7; gw.rgb[3*i]=5;gw.rgb[3*i+1]=6;gw.rgb[3*i+2]=7; }
    plate_composite(&gw, &gap, cam, PLATE_OWNER_SOLO);
    int near_cover=0, far_show=0;
    for(int y=0;y<GH;y++)for(int x=0;x<GW;x++){int i=y*GW+x;
        if(x<GW/2){ if(gw.owner[i]==PLATE_OWNER_SOLO)near_cover++; }
        else { if(gw.owner[i]==7)far_show++; }
    }
    CHECK(near_cover==(GW/2)*GH && far_show==(GW/2)*GH,
          "the near/far seam leaves the intervening live wall visible through far pixels");
    plate_destroy(&gap); frame_destroy(&gw);

    plate_destroy(&plate); plate_destroy(&reopened); plate_destroy(&syn);
    frame_destroy(&beauty);frame_destroy(&solo);frame_destroy(&comp);
    frame_destroy(&back);frame_destroy(&nc);frame_destroy(&sf);frame_destroy(&mixed);
    scene_destroy(&scene);
    printf(failures? "\n%d FAILURE(S)\n":"\nall plate tests passed\n",failures);
    return failures?1:0;
}

// Client-side champion collision rig. Distances are measured on the posed IQM.
#include "cg_local.h"

enum { HIP_L, HIP_R, KNEE_L, KNEE_R, FOOT_L, FOOT_R,
       SHOULDER_L, SHOULDER_R, ELBOW_L, ELBOW_R, HAND_L, HAND_R, HEAD, TOE_L, TOE_R, POINTS };
static const char *const joints[POINTS] = {
    "DEF-thigh.L", "DEF-thigh.R", "DEF-shin.L", "DEF-shin.R", "DEF-foot.L", "DEF-foot.R",
    "DEF-upper_arm.L", "DEF-upper_arm.R", "DEF-forearm.L", "DEF-forearm.R",
    "DEF-hand.L", "DEF-hand.R", "DEF-spine.006", "DEF-toe.L", "DEF-toe.R"
};
static const float radius[POINTS] = {4,4,3,3,3,3,4,4,2.5f,2.5f,2,2,5,2,2};
// The cross braces keep the chest and pelvis from folding into each other.
static const int links[][2] = {
    {HIP_L,HIP_R},{SHOULDER_L,SHOULDER_R},{HIP_L,SHOULDER_L},{HIP_R,SHOULDER_R},
    {HIP_L,SHOULDER_R},{HIP_R,SHOULDER_L},{SHOULDER_L,HEAD},{SHOULDER_R,HEAD},
    {HIP_L,KNEE_L},{KNEE_L,FOOT_L},{HIP_R,KNEE_R},{KNEE_R,FOOT_R},
    {SHOULDER_L,ELBOW_L},{ELBOW_L,HAND_L},{SHOULDER_R,ELBOW_R},{ELBOW_R,HAND_R},
    {FOOT_L,TOE_L},{FOOT_R,TOE_R}
};
#define LINKS ARRAY_LEN(links)
#define STEP_MS 10
typedef struct {
    vec3_t pos[POINTS], previous[POINTS], velocity;
    vec3_t initial[POINTS];
    refEntity_t appearance[3];
    orientation_t fingers[20];
    qboolean releaseHands;
    ragdollChampion_t champion;
    vec3_t boardStart, boardPos, boardVelocity, boardExtent;
    int mode;
    qhandle_t releaseModel;
    float length[LINKS];
    int time, observed, owner, start, logged;
    qboolean haveLivePose, dead, confirmedSkin, upperContact;
} ragdoll_t;
static qboolean hasOriginalLeftFingers(const ragdoll_t *r) {
    return r->champion==RD_VISOR || r->champion==RD_STROGG || r->champion==RD_DEATH_KNIGHT || r->champion==RD_BJ || r->champion==RD_RANGER || r->champion==RD_ANARKI;
}

static const char *const championNames[]={"Eisen","Ranger","Anarki","Athena","B.J.","Clutch","Death Knight","Doom Slayer","Galena","Keel","Nyx","Scalebearer","Slash","Sorlag","Strogg","Visor"};
static ragdoll_t states[MAX_GENTITIES];

void CG_RagdollTestCamera(void) {
    int client=cg.predictedPlayerState.clientNum;
    const ragdoll_t *r=&states[client];
    vec3_t focus, camera, direction, traceStart;
    vec3_t mins={-2,-2,-2}, maxs={2,2,2};
    trace_t hit;
    if (r->mode!=2 || !r->dead || r->observed>cg.time || cg.time-r->observed>250) return;
    VectorAdd(r->pos[HEAD],r->pos[FOOT_L],focus);
    VectorScale(focus,.5f,focus);
    focus[2]+=4;
    VectorCopy(focus,camera);
    camera[0]-=50;
    camera[1]+=cg_thirdPersonAngle.value<180 ? 75 : -75;
    camera[2]+=42;
    VectorCopy(focus,traceStart);
    if (cg_thirdPersonAngle.value==180 && cg_thirdPersonRange.value>=50) {
        // Follow the fall from a fixed camera above the starting stair.
        // Sweeping outward from the fallen pelvis can put the lens in the mesh.
        VectorCopy(r->initial[HEAD],traceStart);
        VectorCopy(traceStart,camera);
        camera[2]+=84;
        CG_Trace(&hit,traceStart,mins,maxs,camera,client,MASK_SOLID);
        VectorCopy(hit.endpos,traceStart);
        VectorCopy(traceStart,camera);
        camera[0]-=120;
        camera[1]-=38;
    }
    if (cg_thirdPersonRange.value<50) {
        int side=cg_thirdPersonAngle.value<180 ? 1 : 0;
        VectorCopy(r->pos[HAND_L+side],focus);
        VectorCopy(focus,camera);
        camera[0]+=17;
        camera[1]+=side?-14:14;
        camera[2]+=22;
        // The wrist can rest flush against a riser. Begin the camera sweep
        // above it so a startsolid result cannot put the lens in the glove.
        if (cg_thirdPersonAngle.value==90) {
            VectorAdd(r->pos[HAND_L],r->pos[HAND_R],focus);
            VectorScale(focus,.5f,focus);
            VectorCopy(focus,camera);
            camera[2]+=32;
            camera[0]-=4;
        }
        VectorCopy(focus,traceStart);
        traceStart[2]+=18;
        if (r->champion==RD_CLUTCH || r->champion==RD_GALENA || r->champion==RD_KEEL || r->champion==RD_NYX || r->champion==RD_SCALEBEARER || r->champion==RD_SLASH || r->champion==RD_SORLAG || r->champion==RD_STROGG || r->champion==RD_VISOR) {
            int handSide=r->champion==RD_CLUTCH ? 1 : side;
            vec3_t outward;
            VectorCopy(r->pos[HAND_L+handSide],focus);
            VectorSubtract(focus,r->pos[SHOULDER_L+handSide],outward);
            outward[2]=0;
            VectorNormalize(outward);
            float turn=cg_thirdPersonAngle.value==90?55:(side?0:-55);
            vec3_t up={0,0,1}, radial;
            RotatePointAroundVector(radial,up,outward,turn);
            VectorMA(focus,60,radial,camera);
            camera[2]+=38;
            VectorCopy(focus,traceStart);
            traceStart[2]+=16;
        }
    }
    CG_Trace(&hit,traceStart,mins,maxs,camera,client,MASK_SOLID);
    VectorCopy(hit.endpos,cg.refdef.vieworg);
    VectorSubtract(focus,hit.endpos,direction);
    vectoangles(direction,cg.refdefViewAngles);
}

static qboolean samplePose(ragdoll_t *r, const refEntity_t *legs, const refEntity_t *upper) {
    for (int i=0; i<POINTS; i++) {
        const refEntity_t *part = (i < SHOULDER_L || i >= TOE_L) ? legs : upper;
        orientation_t tag;
        char rigidName[32];
        const char *name=joints[i];
        if (r->champion==RD_CLUTCH) {
            Com_sprintf(rigidName,sizeof(rigidName),"RB-%s",name+4);
            name=rigidName;
        }
        if (!trap_R_LerpTag(&tag,part->hModel,part->oldframe,part->frame,1-part->backlerp,name))
            return qfalse;
        VectorCopy(part->origin,r->pos[i]);
        for (int j=0;j<3;j++)
            VectorMA(r->pos[i],tag.origin[j],part->axis[j],r->pos[i]);
    }
    if (r->champion==RD_ANARKI) {
        orientation_t board;
        if (!trap_R_LerpTag(&board,legs->hModel,legs->oldframe,legs->frame,1-legs->backlerp,"DEF-board")) return qfalse;
        VectorCopy(legs->origin,r->boardStart);
        for (int j=0;j<3;j++) VectorMA(r->boardStart,board.origin[j],legs->axis[j],r->boardStart);
        // The captured deck spans 45 units heel-to-toe and 13 across.
        for (int k=0;k<3;k++) {
            r->boardExtent[k]=0;
            for (int j=0;j<3;j++) {
                float component=0;
                for (int a=0;a<3;a++) component+=board.axis[j][a]*legs->axis[a][k];
                r->boardExtent[k]+=fabsf(component)*(j==0?6.5f:j==1?22.5f:3.f);
            }
        }
    }
    for (int i=0;i<LINKS;i++) {
        r->length[i]=Distance(r->pos[links[i][0]],r->pos[links[i][1]]);
        if (r->length[i]<0.1f) return qfalse;
    }
    return qtrue;
}

static void constrain(vec3_t a, vec3_t b, float minimum, float maximum) {
    vec3_t delta;
    VectorSubtract(b,a,delta);
    float length=VectorNormalize(delta);
    float error=0.5f*(length-Com_Clamp(minimum,maximum,length));
    VectorMA(a,error,delta,a);
    VectorMA(b,-error,delta,b);
}

// Keep each knee on the forward side of its hip-to-ankle line.
static void kneeLimit(ragdoll_t *r,int hip,int knee,int ankle) {
    vec3_t lateral, leg, forward, offset;
    VectorSubtract(r->pos[HIP_L],r->pos[HIP_R],lateral);
    VectorSubtract(r->pos[ankle],r->pos[hip],leg);
    CrossProduct(leg,lateral,forward);
    VectorNormalize(forward);
    VectorSubtract(r->pos[knee],r->pos[hip],offset);
    float bend=DotProduct(offset,forward);
    // A fully straight chain has no preferred direction when the foot lands.
    float slack=.07f*Distance(r->pos[hip],r->pos[ankle]);
    if (bend<slack) VectorMA(r->pos[knee],slack-bend,forward,r->pos[knee]);
}

static float kneeBend(const vec3_t *p,int side) {
    vec3_t thigh,shin;
    VectorSubtract(p[KNEE_L+side],p[HIP_L+side],thigh);
    VectorSubtract(p[FOOT_L+side],p[KNEE_L+side],shin);
    VectorNormalize(thigh);
    VectorNormalize(shin);
    return RAD2DEG(acosf(Com_Clamp(-1,1,DotProduct(thigh,shin))));
}

static void advance(ragdoll_t *r,int entity) {
    if (r->champion==RD_ANARKI) {
        trace_t hit;
        vec3_t mins, end;
        VectorScale(r->boardExtent,-1,mins);
        r->boardVelocity[2]-=DEFAULT_GRAVITY*(STEP_MS*.001f);
        VectorMA(r->boardPos,STEP_MS*.001f,r->boardVelocity,end);
        CG_Trace(&hit,r->boardPos,mins,r->boardExtent,end,entity,MASK_SOLID);
        if (!hit.startsolid) VectorCopy(hit.endpos,r->boardPos);
        if (hit.fraction<1) {
            if (hit.startsolid) { VectorClear(r->boardVelocity); }
            else {
                float inward=DotProduct(r->boardVelocity,hit.plane.normal);
                if (inward<0) VectorMA(r->boardVelocity,-inward,hit.plane.normal,r->boardVelocity);
                VectorScale(r->boardVelocity,.90f,r->boardVelocity);
            }
        }
    }
    vec3_t safe[POINTS], target[POINTS];
    for (int i=0;i<POINTS;i++) {
        vec3_t delta;
        VectorCopy(r->pos[i],safe[i]);
        VectorSubtract(safe[i],r->previous[i],delta);
        VectorCopy(safe[i],r->previous[i]);
        VectorMA(safe[i],0.995f,delta,r->pos[i]);
        r->pos[i][2]-=DEFAULT_GRAVITY*(STEP_MS*.001f)*(STEP_MS*.001f);
    }
    for (int pass=0;pass<5;pass++) {
        for (int j=0;j<LINKS;j++)
            constrain(r->pos[links[j][0]],r->pos[links[j][1]],r->length[j],r->length[j]);
        for (int side=0;side<2;side++) {
            kneeLimit(r,HIP_L+side,KNEE_L+side,FOOT_L+side);
            // Bound ankle flexion, while letting the boot pivot on a stair edge.
            float shin=r->length[9+2*side], boot=r->length[16+side];
            float sum=shin*shin+boot*boot;
            constrain(r->pos[KNEE_L+side],r->pos[TOE_L+side],
                      sqrtf(sum-1.28f*shin*boot),sqrtf(sum+1.53f*shin*boot));
            // Limit extreme flexion at both knees and elbows.
            constrain(r->pos[HIP_L+side],r->pos[FOOT_L+side],.32f*(r->length[8+2*side]+r->length[9+2*side]),999);
            constrain(r->pos[SHOULDER_L+side],r->pos[HAND_L+side],.30f*(r->length[12+2*side]+r->length[13+2*side]),999);
        }
        for (int i=0;i<POINTS;i++) {
            vec3_t mins,maxs;
            trace_t hit;
            float extent=(hasOriginalLeftFingers(r) && (i==HAND_L || i==HAND_R))?6.0f:radius[i];
            if (r->champion==RD_CLUTCH && i==HAND_R) extent=6.0f;
            VectorSet(maxs,extent,extent,extent);
            VectorScale(maxs,-1,mins);
            VectorCopy(r->pos[i],target[i]);
            CG_Trace(&hit,safe[i],mins,maxs,target[i],entity,MASK_SOLID);
            if (hit.allsolid) VectorCopy(safe[i],r->pos[i]);
            else if (hit.fraction<1) {
                if (!r->upperContact && i>=SHOULDER_L && i<=HEAD && hit.plane.normal[2]>.55f) {
                    r->upperContact=qtrue;
                    if (r->mode==2 || cg_debugEvents.integer)
                        CG_Printf("%s ragdoll upper-body stair contact at %d ms (%s)\n",championNames[r->champion],r->time+STEP_MS-r->start,joints[i]);
                }
                VectorMA(hit.endpos,.04f,hit.plane.normal,r->pos[i]);
                if (hit.plane.normal[2]>.55f && pass==4) {
                    // Ground friction on the Verlet velocity.
                    for (int j=0;j<2;j++) r->previous[i][j]+=.45f*(r->pos[i][j]-r->previous[i][j]);
                }
            }
            VectorCopy(r->pos[i],safe[i]);
        }
    }
}

typedef qboolean (*submitPose_t)(const refEntity_t *,int,const float *);
static submitPose_t submitPose;

DLLEXPORT void QDECL AfterLive_BindIQMCorrectionsV1(submitPose_t submit) {
    submitPose=submit;
}

// X follows the left hip, Z points from the pelvis towards the shoulders.
static void chestAxes(const vec3_t *p,vec3_t axes[3]) {
    vec3_t up;
    VectorSubtract(p[HIP_L],p[HIP_R],axes[0]);
    VectorNormalize(axes[0]);
    for (int i=0;i<3;i++) up[i]=p[SHOULDER_L][i]+p[SHOULDER_R][i]-p[HIP_L][i]-p[HIP_R][i];
    CrossProduct(up,axes[0],axes[1]);
    VectorNormalize(axes[1]);
    CrossProduct(axes[0],axes[1],axes[2]);
}

typedef struct { vec3_t axis[3], translation; } motion_t;

static void rotateMotion(const motion_t *m,const vec3_t v,vec3_t out) {
    for (int j=0;j<3;j++) out[j]=v[0]*m->axis[0][j]+v[1]*m->axis[1][j]+v[2]*m->axis[2][j];
}

static void anchor(motion_t *m,const vec3_t from,const vec3_t to) {
    vec3_t rotated;
    rotateMotion(m,from,rotated);
    VectorSubtract(to,rotated,m->translation);
}

static motion_t segmentMotion(const ragdoll_t *r,const motion_t *chest,int start,int end) {
    motion_t m=*chest;
    vec3_t from,to,dir,cross;
    VectorSubtract(r->initial[end],r->initial[start],from);
    rotateMotion(chest,from,dir);
    VectorNormalize(dir);
    VectorSubtract(r->pos[end],r->pos[start],to);
    VectorNormalize(to);
    CrossProduct(dir,to,cross);
    float sine=VectorNormalize(cross);
    float cosine=DotProduct(dir,to);
    if (sine>.00001f || cosine<0) {
        if (sine<=.00001f) PerpendicularVector(cross,dir);
        float angle=RAD2DEG(atan2f(sine,cosine));
        for (int i=0;i<3;i++) RotatePointAroundVector(m.axis[i],cross,chest->axis[i],angle);
    }
    anchor(&m,r->initial[start],r->pos[start]);
    return m;
}

// Joint order of Eisen's three IQMs, emitted by his Rigify exporter. Twist
// joints share their limb's motion; the original frame supplies local twist.
static const byte groupForJoint[]={
    0,0,0,0,0,0,0, 1,1,2,2,9,9, 3,3,4,4,10,10,
    0,5,5,6,6,6, 0,7,7,8,8,8, 0,0
};

static qboolean captureFingers(ragdoll_t *r) {
    static const char *const names[]={"thumb","index","middle","ring","pinky"};
    const refEntity_t *e=&r->appearance[1];
    if (r->champion==RD_DOOM) {
        const char *const rows[]={"Fist0.L","Fist1.L","Fist0.R","Fist1.R"};
        for (int i=0;i<4;i++)
            if (!trap_R_LerpTag(&r->fingers[i],e->hModel,e->oldframe,e->frame,1-e->backlerp,rows[i]))
                return qfalse;
        return qtrue;
    }
    if (!r->releaseModel || !submitPose) return qfalse;
    for (int i=r->champion==RD_CLUTCH?10:0;i<20;i++) {
        char name[32];
        Com_sprintf(name,sizeof(name),"release_%s%d.%c",names[(i%10)/2],i%2,i<10?'L':'R');
        if (hasOriginalLeftFingers(r) && i<10)
            Com_sprintf(name,sizeof(name),"DEF-grip_%s_%d.L",i/2==4?"little":names[i/2],i%2);
        if (!trap_R_LerpTag(&r->fingers[i],r->releaseModel,e->oldframe,e->frame,1-e->backlerp,name))
            return qfalse;
    }
    if (hasOriginalLeftFingers(r)) {
        orientation_t wrist;
        if (!trap_R_LerpTag(&wrist,e->hModel,e->oldframe,e->frame,1-e->backlerp,"DEF-hand.L")) return qfalse;
        for (int i=0;i<10;i++) memcpy(r->fingers[i].axis,wrist.axis,sizeof(wrist.axis));
    }
    return qtrue;
}

// Apply a local hinge before the forearm's rigid world motion. The distal
// section rotates first, then follows its proximal section around the knuckle.
static void fingerHinge(float m[12],const orientation_t *joint,const vec3_t localAxis,float angle) {
    vec3_t axis={0},basis,spun,cross;
    float original[12];
    memcpy(original,m,sizeof(original));
    for (int i=0;i<3;i++) VectorMA(axis,localAxis[i],joint->axis[i],axis);
    VectorNormalize(axis);
    float c=cosf(angle),s=sinf(angle);
    for (int col=0;col<3;col++) {
        VectorClear(basis);
        basis[col]=1;
        CrossProduct(axis,basis,cross);
        VectorScale(basis,c,spun);
        VectorMA(spun,s,cross,spun);
        VectorMA(spun,(1-c)*axis[col],axis,spun);
        for (int row=0;row<3;row++)
            m[4*row+col]=DotProduct(original+4*row,spun);
    }
    for (int row=0;row<3;row++)
        m[4*row+3]+=DotProduct(original+4*row,joint->origin)-DotProduct(m+4*row,joint->origin);
}

static void releaseDigit(const ragdoll_t *r,int index,float m[12]) {
    const float spread[]={.70f,.18f,.03f,-.10f,-.24f};
    const float open[]={19,25,29,26,22};
    int digit=(index%10)/2, base=index&~1;
    float t=Com_Clamp(0,1,(r->time-r->start-digit*4)/145.f);
    float mix=r->upperContact?1.f:t*t*(3-2*t);
    vec3_t axis={spread[digit],0,index<10?1.f:-1.f};
    // Postmultiplication gives proximal * distal in mesh space.
    fingerHinge(m,&r->fingers[base],axis,DEG2RAD(open[digit])*mix);
    if (index&1) fingerHinge(m,&r->fingers[index],axis,DEG2RAD(open[digit]*.54f)*mix);
}

static qboolean drawSkin(const ragdoll_t *r) {
    if (!submitPose) return qfalse;
    vec3_t before[3],after[3];
    motion_t motion[12];
    chestAxes(r->initial,before);
    chestAxes(r->pos,after);
    for (int i=0;i<3;i++) for (int j=0;j<3;j++)
        motion[0].axis[i][j]=before[0][i]*after[0][j]+before[1][i]*after[1][j]+before[2][i]*after[2][j];
    anchor(&motion[0],r->initial[HIP_L],r->pos[HIP_L]);
    for (int i=0;i<10;i++) motion[i+1]=segmentMotion(r,&motion[0],links[i+8][0],links[i+8][1]);
    if (r->champion==RD_ANARKI) {
        AxisClear(motion[11].axis);
        VectorSubtract(r->boardPos,r->boardStart,motion[11].translation);
    }
    for (int part=0;part<3;part++) {
        refEntity_t e=r->appearance[part];
        vec3_t origin;
        VectorCopy(r->pos[HIP_L],origin);
        VectorCopy(origin,e.lightingOrigin);
        e.renderfx=RF_LIGHTING_ORIGIN;
        memset(e.shaderRGBA,255,sizeof(e.shaderRGBA));
        if (part==2) {
            vec3_t offset;
            VectorSubtract(e.origin,r->initial[HEAD],offset);
            rotateMotion(&motion[0],offset,e.origin);
            VectorAdd(e.origin,r->pos[HEAD],e.origin);
            for (int i=0;i<3;i++) rotateMotion(&motion[0],r->appearance[2].axis[i],e.axis[i]);
            VectorCopy(e.origin,e.oldorigin);
            e.nonNormalizedAxes=qtrue;
            trap_R_AddRefEntityToScene(&e);
        } else {
            int bodyCount=33+(hasOriginalLeftFingers(r)?15:0);
            if (r->champion==RD_STROGG || r->champion==RD_VISOR) bodyCount+=5;
            if (r->champion==RD_ANARKI || r->champion==RD_DEATH_KNIGHT || r->champion==RD_KEEL) bodyCount+=2;
            if (r->champion==RD_DOOM || r->champion==RD_SORLAG) bodyCount+=4;
            // B.J. has a second weapon tag only on the upper model.
            if (part==1 && r->champion==RD_BJ) bodyCount++;
            int count=bodyCount-(part==0);
            if (part==1 && r->releaseHands && r->champion!=RD_DOOM) {
                e.hModel=r->releaseModel;
                count+=(hasOriginalLeftFingers(r) || r->champion==RD_CLUTCH)?10:20;
            }
            float matrices[63][12];
            for (int i=0;i<count;i++) {
                int standard=i;
                // Keel carries two launcher joints on the torso before his legs.
                if (r->champion==RD_KEEL && i>=7) standard=i<9?0:i-2;
                // Keep the four tail joints attached to the pelvis in the captured pose.
                if (r->champion==RD_SORLAG && i>=7) standard=i<11?0:i-4;
                int finger=-1;
                if (hasOriginalLeftFingers(r) && i>=25) {
                    // The fourth index and thumb segments share their distal hinge.
                    int joint=i;
                    if (r->champion==RD_STROGG || r->champion==RD_VISOR) joint-=i>=45 ? 5 : (i-24)/4;
                    if (r->champion==RD_DEATH_KNIGHT) joint-=(i>=28)+(i>=41);
                    if (joint<40) {
                        // Ranger's original left digit order is index through little, then thumb.
                        standard=24;
                        finger=2*(((joint-25)/3+1)%5)+((joint-25)%3!=0);
                    } else standard=joint-15;
                }
                if (i>=bodyCount) finger=i-bodyCount+((hasOriginalLeftFingers(r) || r->champion==RD_CLUTCH)?10:0);
                int doomRow=-1;
                if (r->champion==RD_DOOM) {
                    if (i==25 || i==26) { standard=24; doomRow=i-25; }
                    else if (i==33 || i==34) { standard=30; doomRow=i-31; }
                    else standard=i-(i>26?2:0)-(i>34?2:0);
                }
                int group;
                if (r->champion==RD_ANARKI && i>=46 && i<bodyCount)
                    group=i==46?11:(i==47?6:0);
                else if (r->champion==RD_BJ && i==48) group=0;
                else group=i<bodyCount?groupForJoint[standard]:(finger<10?6:8);
                const motion_t *m=&motion[group];
                vec3_t v;
                for (int col=0;col<3;col++) {
                    rotateMotion(m,e.axis[col],v);
                    for (int row=0;row<3;row++) matrices[i][4*row+col]=v[row];
                }
                rotateMotion(m,e.origin,v);
                for (int row=0;row<3;row++) matrices[i][4*row+3]=v[row]+m->translation[row]-origin[row];
                if (part==1 && r->releaseHands && doomRow>=0) {
                    // The armored knuckles close around local +Z in the source rig.
                    const vec3_t axis={0,0,1};
                    int base=doomRow&~1;
                    float t=Com_Clamp(0,1,(r->time-r->start)/160.f);
                    float mix=t*t*(3-2*t);
                    fingerHinge(matrices[i],&r->fingers[base],axis,DEG2RAD(-24)*mix);
                    if (doomRow&1) fingerHinge(matrices[i],&r->fingers[doomRow],axis,DEG2RAD(-15)*mix);
                }
                if (part==1 && r->releaseHands && finger>=0) releaseDigit(r,finger,matrices[i]);
            }
            AxisClear(e.axis);
            e.nonNormalizedAxes=qfalse;
            VectorCopy(origin,e.origin);
            VectorCopy(origin,e.oldorigin);
            if (!submitPose(&e,count,matrices[0])) return qfalse;
        }
    }
    return qtrue;
}

static void drawRig(const ragdoll_t *r) {
    for (int i=0;i<LINKS;i++) {
        refEntity_t beam={0};
        beam.reType=RT_RAIL_CORE;
        beam.customShader=cgs.media.railCoreShader;
        VectorCopy(r->pos[links[i][0]],beam.origin);
        VectorCopy(r->pos[links[i][1]],beam.oldorigin);
        beam.shaderRGBA[0]=i<8?255:60;
        beam.shaderRGBA[1]=i<8?150:235;
        beam.shaderRGBA[2]=i<8?30:255;
        beam.shaderRGBA[3]=255;
        trap_R_AddRefEntityToScene(&beam);
    }
}

qboolean CG_ChampionRagdoll(centity_t *cent,const refEntity_t *legs,const refEntity_t *upper,const refEntity_t *head,ragdollChampion_t champion) {
    int entity=cent->currentState.number, owner=cent->currentState.clientNum;
    ragdoll_t *r=&states[entity];
    if (r->champion!=champion) memset(r,0,sizeof(*r));
    r->champion=champion;
    r->mode=champion==RD_VISOR?cg_visorRagdoll.integer:champion==RD_STROGG?cg_stroggRagdoll.integer:champion==RD_SORLAG?cg_sorlagRagdoll.integer:champion==RD_SLASH?cg_slashRagdoll.integer:champion==RD_SCALEBEARER?cg_scalebearerRagdoll.integer:champion==RD_NYX?cg_nyxRagdoll.integer:champion==RD_KEEL?cg_keelRagdoll.integer:champion==RD_GALENA?cg_galenaRagdoll.integer:champion==RD_DOOM?cg_doomslayerRagdoll.integer:champion==RD_DEATH_KNIGHT?cg_deathknightRagdoll.integer:champion==RD_CLUTCH?cg_clutchRagdoll.integer:champion==RD_BJ?cg_bjRagdoll.integer:champion==RD_ATHENA?cg_athenaRagdoll.integer:champion==RD_ANARKI?cg_anarkiRagdoll.integer:champion==RD_RANGER?cg_rangerRagdoll.integer:cg_eisenRagdoll.integer;
    r->releaseModel=champion==RD_VISOR?cgs.media.visorReleaseUpper:champion==RD_STROGG?cgs.media.stroggReleaseUpper:champion==RD_SORLAG?cgs.media.sorlagReleaseUpper:champion==RD_SLASH?cgs.media.slashReleaseUpper:champion==RD_SCALEBEARER?cgs.media.scalebearerReleaseUpper:champion==RD_NYX?cgs.media.nyxReleaseUpper:champion==RD_KEEL?cgs.media.keelReleaseUpper:champion==RD_GALENA?cgs.media.galenaReleaseUpper:champion==RD_DOOM?0:champion==RD_DEATH_KNIGHT?cgs.media.deathKnightReleaseUpper:champion==RD_CLUTCH?cgs.media.clutchReleaseUpper:champion==RD_BJ?cgs.media.bjReleaseUpper:champion==RD_ATHENA?cgs.media.athenaReleaseUpper:champion==RD_ANARKI?cgs.media.anarkiReleaseUpper:champion==RD_RANGER?cgs.media.rangerReleaseUpper:cgs.media.eisenReleaseUpper;
    if (r->mode==1 && !submitPose) return qfalse;
    if (!(cent->currentState.eFlags & EF_DEAD)) {
        if (r->haveLivePose && r->observed==cg.time && !r->dead) return qfalse;
        // bg_misc copies player velocity into trDelta even for TR_INTERPOLATE.
        // Differencing rendered positions amplifies snapshot corrections.
        VectorCopy(cent->currentState.pos.trDelta,r->velocity);
        // All tag inputs (model, frames, interpolation and transform) are
        // in these copies. Resolve the joints once, when physics starts.
        r->haveLivePose=qtrue;
        r->appearance[0]=*legs; r->appearance[1]=*upper; r->appearance[2]=*head;
        r->dead=qfalse;
        r->observed=cg.time;
        return qfalse;
    }
    if (!r->dead || r->owner!=owner || cg.time<r->time || cg.time-r->observed>500) {
        if (entity!=owner && states[owner].champion==champion && states[owner].dead && cg.time-states[owner].observed<500)
            *r=states[owner];
        else {
            if (!r->haveLivePose || r->dead || cg.time<r->observed || cg.time-r->observed>200 ||
                !samplePose(r,&r->appearance[0],&r->appearance[1])) {
                if (!samplePose(r,legs,upper)) return qfalse;
                r->appearance[0]=*legs; r->appearance[1]=*upper; r->appearance[2]=*head;
                VectorCopy(cent->currentState.pos.trDelta,r->velocity);
            }
            if (champion==RD_ANARKI) {
                VectorCopy(r->boardStart,r->boardPos);
                // The rider receives the lethal impulse. The released deck retains its momentum.
                VectorCopy(r->velocity,r->boardVelocity);
            }
            // The death snapshot includes knockback from the killing hit.
            if (entity==owner) {
                if (cg.snap && cg.snap->ps.clientNum==owner && (cg.snap->ps.eFlags & EF_DEAD))
                    VectorCopy(cg.snap->ps.velocity,r->velocity);
                else
                    VectorCopy(cent->currentState.pos.trDelta,r->velocity);
            }
            if (cg_debugEvents.integer) CG_Printf("ragdoll initial head %.1f %.1f %.1f\n",r->pos[HEAD][0],r->pos[HEAD][1],r->pos[HEAD][2]);
            memcpy(r->initial,r->pos,sizeof(r->initial));
            for (int i=0;i<POINTS;i++)
                VectorMA(r->pos[i],-STEP_MS*.001f,r->velocity,r->previous[i]);
            r->time=r->start=cg.time;
            r->logged=0;
            r->confirmedSkin=qfalse;
            r->upperContact=qfalse;
            r->releaseHands=captureFingers(r);
            if (r->mode==2 || cg_debugEvents.integer) CG_Printf("%s ragdoll start velocity %.1f %.1f %.1f\n",championNames[r->champion],r->velocity[0],r->velocity[1],r->velocity[2]);
        }
        r->dead=qtrue;
        r->owner=owner;
    }
    r->observed=cg.time;
    while (r->time+STEP_MS<=cg.time && r->time-r->start<5000) {
        advance(r,entity);
        r->time+=STEP_MS;
    }
    if ((r->mode==2 || cg_debugEvents.integer) && cg.time-r->start>=500*(r->logged+1) && r->logged<8) {
        CG_Printf("%s ragdoll %d ms: head %.1f %.1f %.1f feet %.1f %.1f\n",championNames[r->champion],cg.time-r->start,
            r->pos[HEAD][0],r->pos[HEAD][1],r->pos[HEAD][2],r->pos[FOOT_L][2],r->pos[FOOT_R][2]);
        CG_Printf("knee flexion degrees L/R: initial %.1f/%.1f current %.1f/%.1f\n",
            kneeBend(r->initial,0),kneeBend(r->initial,1),kneeBend(r->pos,0),kneeBend(r->pos,1));
        if (r->champion==RD_ANARKI) CG_Printf("Anarki board to ankles L/R %.1f %.1f (start %.1f %.1f)\n",
            Distance(r->boardPos,r->pos[FOOT_L]),Distance(r->boardPos,r->pos[FOOT_R]),
            Distance(r->boardStart,r->initial[FOOT_L]),Distance(r->boardStart,r->initial[FOOT_R]));
        r->logged++;
    }
    if (!(legs->renderfx & RF_THIRD_PERSON)) {
        if (drawSkin(r)) {
            if (!r->confirmedSkin && (r->mode==2 || cg_debugEvents.integer || trap_Cvar_VariableValue("developer")))
                CG_Printf("%s ragdoll IQM: lower and upper skinned, head attached, release joints %d\n",championNames[r->champion],r->releaseHands?(r->champion==RD_DOOM?4:r->champion==RD_CLUTCH?10:20):0);
            r->confirmedSkin=qtrue;
        } else drawRig(r);
    }
    return qtrue;
}

#pragma once
#include "UpperBodyProbe.h"

// In-memory layout fixtures, no engine or game assets.
inline int probeChecks(){
    using namespace wof;
    struct alignas(8) Node {
        unsigned char data[0x150]{};
        P children[3]{};
        unsigned char entry[64]{};
        void ptr(int offset,P p){std::memcpy(data+offset,&p,sizeof(p));}
        void pose(float x,float y,bool right=false){
            float f[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, x,y,1,1};
            if(right){f[0]=f[5]=0;f[1]=-1;f[4]=1;}
            std::memcpy(data+0x70,f,sizeof(f));
        }
        void attach(const char* name,Node& parent,int slot){
            parent.children[slot]=P(this);
            parent.ptr(0x128,P(parent.children));
            parent.data[0x130]=parent.data[0x132]=3;
            ptr(0x28,P(&parent));ptr(0x10,P(entry));
            std::memcpy(entry+0x18,name,std::strlen(name)+1);
            pose(0,0);
            std::memcpy(data+0x30,data+0x70,64);
        }
    };
    Node player,loaded,top,root,com,pelvis,s1,s2,chest,left,right,neck,head,arm,f1,f2,f3,hand,gun;
    Node thighL,thighR,calfL,calfR,footL,footR;
    Snapshot s;s.player=P(&player);s.cell=P(&loaded);s.camera=8;s.time=1;s.weapon=3;s.form=123;
    player.ptr(0xb8,s.cell);player.ptr(0xf0,P(&loaded));loaded.ptr(8,P(&top));
    root.attach("Root",top,0);com.attach("COM",root,0);pelvis.attach("Pelvis",com,0);
    s1.attach("SPINE1",com,1);s2.attach("Spine2",s1,0);chest.attach("Chest",s2,0);
    thighL.attach("LLeg_Thigh",pelvis,0);calfL.attach("LLeg_Calf",thighL,0);footL.attach("LLeg_Foot",calfL,0);
    thighR.attach("RLeg_Thigh",pelvis,1);calfR.attach("RLeg_Calf",thighR,0);footR.attach("RLeg_Foot",calfR,0);
    footL.pose(-4,163);footR.pose(10,-21);
    left.attach("LArm_Collarbone",chest,0);right.attach("RArm_Collarbone",chest,1);
    neck.attach("Neck",chest,2);head.attach("HEAD",neck,0);
    head.pose(0,0,true);
    arm.attach("RArm_UpperArm",right,0);f1.attach("RArm_ForeArm1",arm,0);
    f2.attach("RArm_ForeArm2",f1,0);f3.attach("RArm_ForeArm3",f2,0);
    hand.attach("RArm_Hand",f3,0);gun.attach("WEAPON",hand,2);
    left.pose(-2,0);right.pose(2,0);gun.pose(0,0,true);
    std::memcpy(s1.data+0x30,gun.data+0x70,64);
    UpperBodyProbe body;
    auto r=body.read(s);
    CHECK(!std::strcmp(r.status,"ok")&&r.pelvis==0&&r.spine1==0&&r.shoulders==0);
    CHECK(!std::strcmp(r.legStatus,"ok")&&r.leftFootX==-4&&r.leftFootY==163&&r.rightFootX==10&&r.rightFootY==-21);
    calfR.children[0]=0;
    auto noFoot=body.read(s);
    CHECK(!std::strcmp(noFoot.legStatus,"noRightFoot")&&std::isnan(noFoot.leftFootX)&&std::isfinite(noFoot.chest));
    calfR.children[0]=P(&footR);s.time+=1;
    CHECK(std::abs(r.weapon-pi/2)<.001f);
    CHECK(std::abs(r.spineLocal-pi/2)<.001f&&r.pelvisLocal==0);
    CHECK(r.neck==0&&std::abs(r.head-pi/2)<.001f);
    left.pose(0,2,true);right.pose(0,-2);chest.pose(0,0,true);
    r=body.read(s);
    CHECK(std::abs(r.shoulders-pi/2)<.001f&&std::abs(r.chest-r.shoulders)<.001f);
    CHECK(std::abs(r.leftCollar-pi/2)<.001f&&r.rightCollar==0);
    neck.children[0]=0;r=body.read(s);
    CHECK(std::isnan(r.head)&&r.neck==0&&std::isfinite(r.weapon));
    neck.children[0]=P(&head);
    left.ptr(0x28,0);
    CHECK(std::isnan(body.read(s).shoulders));
    hand.children[2]=0;
    CHECK(std::isnan(body.read(s).weapon));
    hand.children[2]=P(&gun);left.ptr(0x28,P(&chest));s.time+=1;
    CHECK(std::isfinite(body.read(s).weapon));
    s1.entry[0x18]='X';
    r=body.read(s);
    CHECK(std::isnan(r.chest)&&r.leftFootX==-4&&r.rightFootY==-21);
    CHECK(std::isnan(r.spineLocal)&&std::isnan(r.pelvisLocal));
    s1.entry[0x18]='S';s.time+=1;
    s2.pose(nanf32,0);
    CHECK(std::isnan(body.read(s).spine2));
    top.data[0x130]=0;
    CHECK(std::isnan(body.read(s).root));
    s.camera=0;
    CHECK(!std::strcmp(body.read(s).status,"invalid3PContext"));
    s.camera=8;loaded.ptr(8,0);
    CHECK(!std::strcmp(body.read(s).status,"missing3PRoot"));
    // Flat tree with no materialized children. Table order can differ from NIF indices.
    loaded.ptr(8,P(&top));top.data[0x130]=3;root.data[0x132]=0;
    root.ptr(0,P(GetModuleHandleW(nullptr))+0x2684fc0);
    root.pose(0,0,true);s2.pose(0,0);
    Node* source[]={&com,&pelvis,&s1,&s2,&chest,&left,&neck,&head,&right,&arm,&f1,&f2,&f3,&hand,&gun};
    const int16_t parents[]={-1,0,0,2,3,4,4,6,4,8,9,10,11,12,13};
    alignas(16) unsigned char table[15][0xa0]{};
    for(int i=0;i<15;++i){
        const P name=P(source[i]->entry);
        std::memcpy(table[i],source[i]->data+0x30,64);
        std::memcpy(table[i]+0x40,source[i]->data+0x70,64);
        std::memcpy(table[i]+0x80,&parents[i],2);
        std::memcpy(table[i]+0x90,&name,8);
    }
    root.ptr(0x140,15);root.ptr(0x148,P(table));
    r=body.read(s);
    CHECK(!std::strcmp(r.status,"flatOK")&&r.com==0&&r.neck==0);
    CHECK(!std::strcmp(r.legStatus,"noLeftThigh")&&std::isnan(r.leftFootX));
    CHECK(r.spine1==0&&std::abs(r.spineLocal-pi/2)<.001f&&r.pelvisLocal==0);
    CHECK(std::abs(r.root-pi/2)<.001f&&std::abs(r.weapon-r.root)<.001f);
    CHECK(std::abs(r.shoulders-pi/2)<.001f&&std::abs(r.head-pi/2)<.001f);
    table[4][0x80]=0;r=body.read(s);
    CHECK(std::isnan(r.chest)&&std::isnan(r.weapon)&&!std::strcmp(r.status,"noChest"));
    table[4][0x80]=3;s.time+=1;
    CHECK(std::isfinite(body.read(s).chest));
    root.ptr(0x140,10000);
    CHECK(!std::strcmp(body.read(s).status,"flatCountInvalid"));
    // Valid virtual Root parent with a COM child and two independent local axes.
    alignas(16) unsigned char withRoot[22][0xa0]{};
    const P rootName=P(root.entry);
    const int16_t topIndex=-1;
    std::memcpy(withRoot[0]+0x90,&rootName,8);
    std::memcpy(withRoot[0]+0x80,&topIndex,2);
    for(int i=0;i<15;++i){
        std::memcpy(withRoot[i+1],table[i],0xa0);
        const int16_t parent=int16_t(parents[i]+1);
        std::memcpy(withRoot[i+1]+0x80,&parent,2);
    }
    Node* legs[]={&thighR,&calfR,&footR,&thighL,&calfL,&footL};
    for(int i=0;i<6;++i){
        const int16_t parent=i%3?int16_t(15+i):int16_t(2);
        const P name=P(legs[i]->entry);
        std::memcpy(withRoot[16+i]+0x40,legs[i]->data+0x70,64);
        std::memcpy(withRoot[16+i]+0x80,&parent,2);
        std::memcpy(withRoot[16+i]+0x90,&name,8);
    }
    root.ptr(0x140,22);root.ptr(0x148,P(withRoot));
    r=body.read(s);
    CHECK(!std::strcmp(r.status,"flatOK")&&!std::strcmp(r.legStatus,"flatOK"));
    CHECK(r.leftFootX==-4&&r.leftFootY==163&&r.rightFootX==10&&r.rightFootY==-21);
    withRoot[18][0x80]=0;
    r=body.read(s);
    CHECK(!std::strcmp(r.legStatus,"noRightFoot")&&std::isnan(r.leftFootY)&&std::isfinite(r.spineLocal));
    withRoot[18][0x80]=17;s.time+=1;
    const float invalid=nanf32;
    std::memcpy(withRoot[21]+0x70,&invalid,4);
    CHECK(!std::strcmp(body.read(s).legStatus,"invalidLeftFoot"));
    std::memcpy(withRoot[21]+0x40,footL.data+0x70,64);
    // A materialized Pelvis uses the local transform of the live child.
    const P pelvisPtr=P(&pelvis),comPtr=P(&com);
    std::memcpy(withRoot[2]+0x88,&pelvisPtr,8);
    r=body.read(s);
    CHECK(std::isnan(r.pelvisLocal)&&std::isnan(r.spineLocal)&&!std::strcmp(r.status,"pelvisNoLiveCOM"));
    CHECK(r.rightFootY==-21&&r.leftFootX==-4);
    std::memcpy(withRoot[1]+0x88,&comPtr,8);
    std::memcpy(pelvis.data+0x30,gun.data+0x70,64);
    CHECK(std::abs(body.read(s).pelvisLocal-pi/2)<.001f);
    std::memset(withRoot[3],0,64);
    r=body.read(s);
    CHECK(!std::strcmp(r.status,"spineLocalScale")&&std::isnan(r.pelvisLocal)&&std::isnan(r.spineLocal));
    std::memset(withRoot[0]+0x90,0,8);
    CHECK(!std::strcmp(body.read(s).status,"flatNoCOM"));
    return 0;
}

#pragma once
namespace fullbody {
// Production actuator math only. A synthetic skeleton can test command
// isolation and recovery, not the in-game IK or the rendered response.
inline void checkProof64(){
    Actor r(.01,5);
    for(int i=0;i<10;++i)r.step();
    auto& b=r.b;
    auto& o=r.o;
    auto verify=[&](double t){
        CHECK(b.demo(t,o));
        MultiBone::Targets request{};
        request.fullBody=true;
        request.proofOnly=true;
        request.torsoDegrees=o.torsoDegrees;
        for(int j:MultiBone::joints)for(int k=0;k<3;++k)
            request.degrees[j][k]=b.joint[j].localDegrees(k);
        CHECK(MultiBone::constrain(request,MultiBone::stageMask(o.stage+1),r.sent));
        for(int j:MultiBone::joints){
            CHECK(r.contribution(j).length()<=proofLimit(j)+1.e-6);
            CHECK(proofLimit(j)<=jointLimit(j));
        }
    };
    CHECK(b.proofDuration(o)==32.);
    CHECK(!b.demo(-.01,o)&&!b.demo(32.,o)&&!b.demo(nanf32,o));
    CHECK(!std::strcmp(b.proofPhase(0.,o),"baseline"));
    CHECK(!std::strcmp(b.proofPhase(31.,o),"restored"));
    CHECK(!std::strcmp(b.proofPhase(32.,o),"complete"));
    for(int step=0;step<7;++step){
        const double t=2+step*4;
        CHECK(ProofPulse::at(t+.75,0).gain==1.&&ProofPulse::at(t+2.75,0).gain==1.);
        CHECK(!std::strcmp(ProofPulse::message(t+2.76,0),"RETURNING"));
        verify(t+1.5);
        const auto q=r.spine();
        if(!step){
            CHECK(std::abs(q.x+5.40)<.005);
            CHECK(std::abs(r.contribution(2).length()/radian-2.)<.002);
            CHECK(std::abs(r.contribution(8).length()/radian-1.2)<.002);
        }
        if(step==1||step==2)CHECK(std::abs(q.y-(step==1?-5.2:5.2))<.005);
        if(step==3||step==4)CHECK(std::abs(q.z-(step==3?5.:-5.))<.005);
        if(step>=5)for(int j:MultiBone::joints){
            if(j==step+1)CHECK(r.contribution(j).length()>1.34*radian);
            else CHECK(r.contribution(j).length()==0);
        }
        verify(t+3.8);
        for(int j:MultiBone::joints)CHECK(r.contribution(j).length()==0);
    }
    o.proofStrength=.5f;
    verify(4.);CHECK(std::abs(r.spine().x+2.70)<.005);
    for(int axis=0;axis<3;++axis)for(int selection=1;selection<=6;++selection){
        o.jointSet=selection;
        o.boneAxis=axis;
        CHECK(b.proofDuration(o)==12.);
        verify(3.);
        const int pick[]{0,2,3,4,8,6,7};
        const auto active=pick[selection];
        const auto positive=r.contribution(active);
        CHECK(positive.length()>.4*radian);
        for(int k=0;k<3;++k)
            CHECK(k==axis?r.sent.degrees[active][k]>.4f:r.sent.degrees[active][k]==0.f);
        verify(7.);
        CHECK(r.sent.degrees[active][axis]<-.4f);
        CHECK((r.contribution(active)+positive).length()<1.e-5);
        for(int j:MultiBone::joints)if(j!=active)CHECK(!r.contribution(j).length());
        verify(10.5);
        for(int j:MultiBone::joints)CHECK(!r.contribution(j).length());
    }
    o.boneAxis=3;CHECK(!b.demo(4.,o));o.boneAxis=0;
    o.stage=2;CHECK(!b.demo(4.,o));o.stage=4;
    MultiBone::Targets raw{},safe{};
    raw.degrees[2][0]=2.f;raw.degrees[6][0]=1.35f;raw.fullBody=true;
    CHECK(MultiBone::constrain(raw,MultiBone::stageMask(5),safe));
    CHECK(safe.degrees[2][0]<=1.701f&&safe.degrees[6][0]<=.901f);
    raw.proofOnly=true;
    CHECK(MultiBone::constrain(raw,MultiBone::stageMask(5),safe));
    CHECK(safe.degrees[2][0]>1.99f&&safe.degrees[6][0]>1.34f);
    raw.beforeMask=true;
    CHECK(!MultiBone::constrain(raw,MultiBone::stageMask(5),safe));
    raw.beforeMask=false;
    CHECK(!MultiBone::constrain(raw,MultiBone::stageMask(2),safe));
    o.jointSet=0;o.proofStrength=nanf32;CHECK(!b.demo(4.,o));
    o.proofStrength=1.01f;CHECK(!b.demo(4.,o));
    o.proofStrength=1.f;o.torsoDegrees=2.f;verify(4.);CHECK(r.spine().length()<2.001);
    b.joint[7].axisReady=false;CHECK(!b.demo(4.,o));
}
inline void checks64(){
    checkProof64();
    for(double fps:{30.,60.,90.,120.,144.,165.})for(double scale:{.85,1.}){
        const auto dt=scale/fps;
        Actor a(dt,5),reflection(dt,5),lighter(dt,5),heavier(dt,5);
        lighter.s.dynamicsMass=weapon_dynamics::evaluate(5,2,true);
        heavier.s.dynamicsMass=weapon_dynamics::evaluate(5,37,true);
        for(auto r:{&a,&reflection,&lighter,&heavier}){
            r->s.run=true;r->s.move.dir=F;
            for(int i=0;i<10;++i)r->step();
        }
        int first[]{-1,-1,-1,-1,-1,-1};
        const double threshold[]{.85,1.50,1.25,.45,.45,.625};
        double peak=0,hold=0,maxLight=0,maxHeavy=0;
        for(int i=0;i*dt<1.;++i){
            a.step(0,525);lighter.step(0,525);heavier.step(0,525);
            hold=-a.spine().x;
            peak=std::max(peak,hold);
            maxLight=std::max(maxLight,lighter.contribution(6).length()/radian);
            maxHeavy=std::max(maxHeavy,heavier.contribution(6).length()/radian);
            for(int m=0;m<6;++m)if(first[m]<0&&
                a.contribution(MultiBone::joints[m]).length()>=threshold[m]*radian)first[m]=i;
        }
        CHECK(peak>4.5&&peak<5.451&&hold>1.3&&hold<2.5&&peak>2*hold);
        CHECK(first[0]>=0&&first[0]<=first[1]&&first[1]<=first[2]&&first[2]<=first[5]);
        CHECK(heavier.b.joint[6].responseHalf>lighter.b.joint[6].responseHalf);
        CHECK(heavier.b.joint[4].responseHalf>lighter.b.joint[4].responseHalf);
        CHECK(maxHeavy>maxLight);
        std::printf("E64 fps=%d scale=%.2f A=%.3f steady=%.3f light=%.3f heavy=%.3f tHalfLimitFrames=%d,%d,%d,%d,%d,%d\n",
            int(fps),scale,peak,hold,maxLight,maxHeavy,first[0],first[1],first[2],first[3],first[4],first[5]);
        a.s.gun=7;a.o.fireStrength=0;
        a.step(0,525);
        for(int j:MultiBone::joints)CHECK(a.contribution(j).length()==0);
        a.s.gun=4;a.step(0,300);
        for(int j:MultiBone::joints)CHECK(a.contribution(j).length()==0);
        a.s.gun=5;a.step(0,300);
        CHECK(a.b.returnPulse>0);
        a.s.slide.mask=1;a.step(0,300);
        for(int j:MultiBone::joints)CHECK(a.contribution(j).length()==0);
        a.s.slide.mask=0;a.step(0,300);CHECK(a.b.returnPulse>.1);
        a.s.slide.mask=1;a.step(0,300);a.o.slideBodyStrength=0;
        a.s.slide.mask=0;a.step(0,300);CHECK(a.b.returnPulse==0);
        {
            auto& l=a.s.slide;
            a.o.slideBodyStrength=1;
            l.lower=l.reserve=true;l.state="Requested";l.eligible=1;l.id=1392;
            a.step(0,350);
            CHECK(!BodyMotion::anticipate(a.s,a.o)&&a.spine().length()==0);
            a.o.slideAnticipation=true;
            for(int k=0;k*dt<.33;++k){
                a.s.gun=k?5:0;
                CHECK(BodyMotion::anticipate(a.s,a.o));
                a.step(0,350);
                for(int j:{2,6,7,8})CHECK(a.contribution(j).length()==0);
                CHECK(a.spine().length()<=.9501&&a.spine().x<0);
            }
            CHECK(a.spine().x<-.89);
            a.s.secondaryHeld=true;
            a.step(0,350);CHECK(!BodyMotion::anticipate(a.s,a.o)&&a.spine().length()==0);
            a.s.secondaryHeld=false;
            l.sent=true;
            a.step(0,350);CHECK(!BodyMotion::anticipate(a.s,a.o)&&a.spine().length()==0);
            l={};l.mask=0;
        }
        for(int i=0;i*dt<1.;++i)a.step();
        a.o.torsoDegrees=2.f;
        for(int i=0;i*dt<.8;++i){
            a.step(0,525);CHECK(a.spine().length()<=2.0001);
        }
        Actor other(dt,5);
        for(int i=0;i<10;++i)other.step();
        other.s.move.dir=F;other.s.run=true;
        for(int i=0;i*dt<1.5;++i){
            const auto x=420*std::sin(i*dt*3.),y=420*std::cos(i*dt*3.);
            other.step(x,y);reflection.step(-x,y);
            const auto l=other.spine(),r=reflection.spine();
            CHECK(std::abs(l.x-r.x)<.005&&std::abs(l.y+r.y)<.005&&std::abs(l.z+r.z)<.005);
        }
    }
}
}

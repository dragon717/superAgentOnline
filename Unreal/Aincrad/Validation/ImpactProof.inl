// Mac Development only. Exercise ordinary first-floor streaming and effects.
// The reproducible meteor uses the same falling bolt, radius, collision and
// destruction code as a player cast. No alternate geometry is created here.
if(mode==TEXT("deepwater")){
    dt=1.f/30.f;
    if(!L.Floor){good=false;Complete();return;}
    if(n==1){
        ain::V entry{-41.,-2851.3,0.};
        const auto line=ain::water::level(entry-field::origin);
        entry.z=line.z+field::origin.z+1.56;
        if(!line.wet() || !L.Floor->Stream.collision(L.Base,entry)){good=false;Complete();return;}
        s.player={entry,.16,-.10,entry.z+ain::eyeHeight};
        s.unsupported=true;s.fallSpeed=0.;
        L.Floor->Next=0.;
    }
    if(n>=65 && n<423)c.drive=1.;
    if(n==32 || n==58 || n==164 || n==267 || n==424)
        Capture(FString::Printf(TEXT("ford-%03d"),n),L);
    if(n==58 || n==164 || n==267 || n==424){
        const auto line=ain::water::level(s.feet());
        const double draft=line.wet()?line.z-s.feet().z:0.;
        UE_LOG(LogTemp,Display,TEXT("WATER_CROSS n=%d y=%.3f draft=%.3f eye_clearance=%.3f waves=%d fall=%d"),
            n,s.player.foot.y,draft,s.head().z-s.feet().z-draft,int(s.sim.waterMotion.active.size()),int(s.unsupported));
        good&=!s.unsupported && s.head().z-s.feet().z-draft>.26;
        if(n==58)good&=std::abs(draft-ain::water::wadeLimit)<.01;
        if(n==164)good&=s.player.foot.y> -2847. && !s.sim.waterMotion.active.empty();
        if(n==424)good&=s.player.foot.y> -2837. && draft<=.12;
    }
    if(n==432)Complete();
    return;
}
if(mode==TEXT("falls")){
    dt=1.f/30.f;
    if(!s.catalogue || !L.Surf || !L.Surf->Curtain || s.catalogue->sheets.empty()){
        good=false;Complete();return;
    }
    auto sample=[&](const auto& stage,double side){
        auto delta=stage.botCenter-stage.topCenter;delta.z=0.;
        auto direction=ain::unit(delta);
        auto p=stage.topCenter+delta*.49+direction*stage.outBulge+
            ain::cross(field::Z,direction)*side-field::origin;
        p.z=60.;const auto sheet=s.catalogue->sheetAt(p);
        if(!sheet.falling())return ain::V{};
        p.z=sheet.z;return p;
    };
    const auto& falls=ain::land::dreamWaterfallStages();
    auto target=sample(falls[1],6.8);
    if(n==1){
        for(auto& stage:falls){
            for(double side:{-1.,1.}){
                auto p=sample(stage,stage.hasDividerReef?side*6.8:side*3.5);
                const auto surface=s.surfaceAt(p);
                const double distance=s.catalogue->hitSheet(p+field::Z*2.,-field::Z,3.);
                const bool ok=surface.falling() && std::abs(distance-2.)<.002;
                good&=ok;
                UE_LOG(LogTemp,Display,TEXT("WATER_FALL stage=%d side=%.0f z=%.3f vz=%.3f ray=%.5f ok=%d"),
                    stage.stage,side,p.z+field::origin.z,surface.stream.z,distance,int(ok));
            }
        }
        const bool gap=ain::length(sample(falls[1],0.))<.001;
        UE_LOG(LogTemp,Display,TEXT("WATER_GAP open=%d"),int(gap));
        good&=gap;
        ain::V foot{-32.,-2835.,0.};
        foot.z=ain::land::field(foot.x,foot.y);
        if(!L.Floor || !L.Floor->Stream.collision(L.Base,foot)){good=false;Complete();return;}
        bool placed=false;
        for(double h:{0.,.22,-.22,.45,-.45,.84,-.84,1.42,-1.42}){
            const auto p=foot+field::Z*h;auto on=p;
            if(ain::groundFoot(L.Base,on)){foot=on;placed=true;break;}
        }
        if(!placed){good=false;Complete();return;}
        const auto view=ain::unit(target+field::origin-foot-field::Z*ain::eyeHeight);
        s.player={foot,std::atan2(view.x,view.y),std::asin(view.z),foot.z+ain::eyeHeight};
        L.Floor->Next=0.;
    }
    if(n==63 || n==76 || n==112 || n==222)Capture(FString::Printf(TEXT("cascade-%03d"),n),L);
    if(n==68){
        const auto ray=s.trace(target+field::Z*1.8,-field::Z,3.);
        UE_LOG(LogTemp,Display,TEXT("WATER_RAY water=%d delta=%.4f"),int(ray.kind==field::Species::Water),ain::length(ray.at-target));
        good&=ray.kind==field::Species::Water && ain::length(ray.at-target)<.01;
        s.area(field::Element::Water,ray.at,3.,1.,s.aim());
    }
    if(n==76 || n==112 || n==168 || n==222){
        for(const auto& pulse:s.sim.waterMotion.active)if(pulse.stream.z<-.05){
            UE_LOG(LogTemp,Display,TEXT("WATER_SOURCE n=%d kind=%d age=%.4f lift=%.3f"),n,int(pulse.cause),s.sim.now-pulse.born,pulse.lift);
        }
        double displacement=0.;
        const auto* section=L.Surf->Curtain->GetProcMeshSection(0);
        if(!section || section->ProcVertexBuffer.Num()!=L.Surf->Rest.Num()){good=false;Complete();return;}
        for(int i=0;i<L.Surf->Rest.Num();i++)
            displacement=std::max(displacement,(section->ProcVertexBuffer[i].Position-L.Surf->Rest[i]).Size());
        UE_LOG(LogTemp,Display,TEXT("WATER_FALL frame=%d displacement_cm=%.4f"),n,displacement);
        if(n==76)good&=displacement>2.;
        if(n==222)good&=displacement<.001;
    }
    if(n>=225)Complete();
    return;
}
if(mode==TEXT("worldwrite") || mode==TEXT("worldread")){
    const bool fresh=mode==TEXT("worldwrite");
    const auto bridge=ain::V{ain::land::bridgeCenterX+.58,ain::land::bridgeCenterY+.5,
        ain::land::bridgeDeckZ(ain::land::bridgeCenterY+.5)+.045};
    if(!L.Floor || !s.catalogue){good=false;Complete();return;}
    if(n==5 && fresh){
        s.impactWorld(bridge-field::origin,field::Y,2.45,6.2,true);
        s.impactWorld(field::firewood,field::Y,.41,3.);
        s.kept.salvage={2.2,5.4,0};s.kept.task=field::Errand::Inspect;
        s.kept.noticed=s.kept.worldTime-2.34;s.offline(0.);
        s.hurtResident(0,100.,s.head(),{},field::Element::Vortex);
        L.bWaitingSave=true;
    }
    if(n==24){
        const auto& damage=s.sim.breakage;
        auto file=L.Path+(L.MatterSlot==1?TEXT(".matter.b"):TEXT(".matter"));
        good&=IFileManager::Get().FileExists(*file) && damage.spans!=0 &&
            damage.broken(ain::breakage::stumpId) && !s.sim.logs.empty() &&
            s.sim.logs.front().falling;
        auto probe=bridge;ain::World test;
        good&=L.Floor->Stream.collision(test,bridge) && !ain::groundFoot(test,probe);
        UE_LOG(LogTemp,Display,TEXT("MATTER_PROOF write=%d mask=%u stump=%d supported=%d ok=%d"),int(fresh),
            damage.spans,int(damage.broken(ain::breakage::stumpId)),int(ain::groundFoot(test,probe)),int(good));
        Complete();
    }
    return;
}
if(mode==TEXT("riverhit") || mode==TEXT("riverfilm") || mode==TEXT("bridgehit") ||
   mode==TEXT("bridgefilm") || mode==TEXT("banktree") || mode==TEXT("rippletest")){
    const bool high=FParse::Param(FCommandLine::Get(),TEXT("HighBank"));
    const bool bridge=mode==TEXT("bridgehit") || mode==TEXT("bridgefilm");
    const bool playerCast=FParse::Param(FCommandLine::Get(),TEXT("PlayerCast"));
    const bool trees=mode==TEXT("banktree");
    const bool clip=mode==TEXT("riverfilm") || mode==TEXT("bridgefilm");
    dt=1.f/24.f;
    if(n==1 && !ui.atCreek)ui.crossing=high || trees?field::Interface::Crossing::HighBank:field::Interface::Crossing::LowBank;
    if(n<4)return;
    if(!L.Creek->Model || !L.Floor || !ui.atCreek || !s.catalogue || !L.Dressing->ReactiveWater){
        good=false;Complete();return;
    }
    auto& model=L.Creek->Model->s;
    const auto& damage=s.sim.breakage;
    if(bridge){
        const double bx=ain::land::bridgeCenterX,by=ain::land::bridgeCenterY;
        const ain::V target{bx+.58,by+.5,ain::land::bridgeDeckZ(by+.5)+.045};
        const bool atBridge=FParse::Param(FCommandLine::Get(),TEXT("BridgeView"));
        if(n==4 && atBridge){
            good&=ain::length(s.player.foot-ain::V{bx+.52,by+8.4,ain::land::bridgeDeckZ(by+8.4)})<.2;
            UE_LOG(LogTemp,Display,TEXT("BRIDGE_ENTRY xyz=%.3f %.3f %.3f ready=%d"),s.player.foot.x,s.player.foot.y,s.player.foot.z,int(good));
        }
        if(n==4 && !atBridge){
            const double y=by+(playerCast?8.4:5.7);
            auto position=ain::V{bx+.52,y,ain::land::bridgeDeckZ(y)+.04};
            if(!L.Floor->Stream.collision(L.Base,position) || !ain::groundFoot(L.Base,position)){
                good=false;Complete();return;
            }
            s.player={position,ain::pi,playerCast?-.29:-.63,position.z+ain::eyeHeight};
            L.Floor->Next=0.;
        }
        if(n==59){
            auto foot=target;const bool solid=ain::groundFoot(L.Base,foot);
            UE_LOG(LogTemp,Display,TEXT("BRIDGE_PROOF before solid=%d mask=%u"),int(solid),damage.spans);
            good&=solid;
        }
        if(playerCast && n>=63 && n<=82){
            if(!atBridge){
                c.hasRay=true;c.rayOrigin=s.head();c.ray=ain::unit(target-field::origin-s.head());
                c.look=true;c.yaw=std::atan2(c.ray.x,c.ray.y);c.pitch=std::asin(c.ray.z);
            }
            if(n==63){c.choose=4;c.book=field::Tool::Spell;c.press=true;}
            if(n==82){
                good&=s.attack.casting && s.magic==4 && ain::length(s.attack.target+field::origin-target)<1.;
                UE_LOG(LogTemp,Display,TEXT("BRIDGE_CAST skill=%d held=%.3f error=%.3f"),
                    s.magic,s.attack.charge,ain::length(s.attack.target+field::origin-target));
                c.release=true;
            }
        }
        if(playerCast && n>=83 && n<156){
            const auto aim=target-field::origin-s.head();
            c.look=true;c.yaw=std::atan2(aim.x,aim.y);
            const double down=field::smooth((n-83.)/20.)*(1.-field::smooth((n-129.)/25.));
            const double pitch=std::asin(ain::unit(aim).z);
            c.pitch=pitch+(-.61-pitch)*down;
        }
        if(!playerCast && n==67){
            const auto local=target-field::origin;
            s.sim.bolts.push_back({field::Element::Meteor,local+field::Z*19.,local-field::Z*.38,1.26,0.,.72,0.,0});
        }
        if(n==117 || n==179){
            auto foot=target;
            const bool solid=ain::groundFoot(L.Base,foot);
            const bool broken=damage.spans!=0;
            UE_LOG(LogTemp,Display,TEXT("BRIDGE_PROOF n=%d solid=%d mask=%u shards=%d ripples=%d"),
                n,int(solid),damage.spans,int(damage.pieces.size()),int(s.sim.waterMotion.active.size()));
            good&=n==117?(!solid && broken):(solid && !broken);
            good&=s.sim.debris.empty() && s.sim.craters.empty();
        }
        if(n==156)ui.crossing=field::Interface::Crossing::Restart;
        if(clip && n>=42 && n<198)Capture(FString::Printf(TEXT("bridge-%04d"),n-42),L);
        if(!clip && (n==59 || n==81 || n==86 || n==98 || n==112 || n==131 || n==151 || n==180))
            Capture(FString::Printf(TEXT("bridge-%03d"),n),L);
        if(n==198)Complete();
        return;
    }
    if(trees){
        if(n==5){s.player.yaw=2.40359;s.player.pitch=.018;}
        if(n==92){
            double best=1.e6;ain::V where{};
            s.catalogue->visit(s.feet()-ain::V{22,22,5},s.feet()+ain::V{22,22,18},[&](uint32_t,const auto& piece){
                if(piece.kind!=ain::breakage::Kind::Tree)return;
                const auto foot=piece.centre()-field::Z*piece.half().z;
                const auto d=foot-s.feet();const double dist=length(d);
                if(dist<4. || dist>20. || dot(unit(d),s.aim())<.78)return;
                const double error=dist+16.*(1.-dot(unit(d),s.aim()));
                if(error<best){where=foot;best=error;}
            });
            if(best>100.){good=false;Complete();return;}
            UE_LOG(LogTemp,Display,TEXT("BANK_TREE target %.3f %.3f %.3f"),where.x,where.y,where.z);
            s.area(field::Element::Cleave,where+field::Z,1.38,2.,s.aim());
        }
        if(n==166)ui.crossing=field::Interface::Crossing::Restart;
        if(n==90 || n==102 || n==114 || n==128 || n==154 || n==183)
            Capture(FString::Printf(TEXT("tree-%03d"),n),L);
        if(n==190)Complete();
        return;
    }
    if(mode==TEXT("rippletest")){
        if(n==4){
            auto p=tide::site+ain::V{12.,-4.8,0.};
            p.z=tide::bed(p-tide::site);
            if(!L.Floor->Stream.collision(L.Base,p) || !ain::groundFoot(L.Base,p)){good=false;Complete();return;}
            s.player={p,-.66,-.86,p.z+ain::eyeHeight};
        }
        if(n==69 || n==114)ui.crossing=field::Interface::Crossing::Throw;
        if(n==81 || n==103){
            bool splash=false;
            for(const auto& wave:model.swell.active)if(wave.cause==ain::water::Cause::Stone &&
                ain::length(wave.at-model.lure)<.25)splash=true;
            UE_LOG(LogTemp,Display,TEXT("STONE_SPLASH n=%d active=%d lure=%d"),n,int(splash),model.lureIndex);
            good&=model.lureIndex==-2 && splash;
        }
        if(n==68 || n==73 || n==81 || n==89 || n==103 || n==135)
            Capture(FString::Printf(TEXT("stone-%03d"),n),L);
        if(n>=150)Complete();
        return;
    }
    if(n%24==0 || n==238){
        UE_LOG(LogTemp,Display,TEXT("FLOW_PROOF t=%.4f pulses=%d cracks=%d shards=%d debrisWaves=%d triangles=%d visible=%d"),
            model.time(),int(model.swell.active.size()),model.broken,int(damage.pieces.size()),int(s.sim.waterMotion.active.size()),
            int(L.Surf->Drops.faces.size()),int(L.Surf->Active));
    }
    if(clip && n>=106 && n<370)Capture(FString::Printf(TEXT("river-%04d"),n-106),L);
    if(!clip && (n==54 || n==125 || n==186 || n==210 || n==227 || n==236 || n==239 ||
       n==242 || n==246 || n==250 || n==255 || n==263 || n==272 || n==294 || n==322 || n==365))
        Capture(FString::Printf(TEXT("river-%03d"),n),L);
    if(n==370){
        good&=model.broken>0 && model.beasts[0].blows>0 && model.beasts[1].blows>0;
        Complete();
    }
    return;
}

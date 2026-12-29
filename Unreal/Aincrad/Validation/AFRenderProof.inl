// Development-only, non-saving field proof. The GM is driven by its real
// ray/slider paths, so a label that merely changes text cannot pass.
if(mode==TEXT("aflab")){
    constexpr int slot=4,role=6;
    const auto mark=ain::people::town::mark(s,slot);
    constexpr double view=1.5*ain::pi;
    s.player.foot=field::origin+mark-field::heading(view)*.83;
    s.player.eyeZ=s.player.foot.z+ain::eyeHeight;
    s.player.yaw=view-.17;s.player.pitch=.043;
    auto drag=[&](double fraction){
        bool moved=false;
        for(int k=0;k<ui.count;k++){
            const auto& p=ui.panels[k];if(p.id!=121)continue;
            auto position=ui.position(121,p.x+(2*fraction-1)*p.rail.half,p.y+p.rail.y);
            auto ray=ain::unit(position-s.head());
            moved=ui.pointerSlider(c,s.head(),ray,true,true);
            ui.pointerSlider(c,s.head(),ray,false,false);
            break;
        }
        good&=moved;
        UE_LOG(LogTemp,Display,TEXT("AF_LAB_RAIL tab=%d t=%.2f moved=%d ok=%d"),ui.gmTab,fraction,int(moved),int(good));
    };
    auto& actor=ui.residents.actors[role];auto& test=ui.lessonDesk;
    if(n==1)actor.pose(ain::portrait::Neutral);
    if(n==18)Capture(TEXT("aflab-01-neutral"),L);
    if(n==20){ui.gmTab=3;c.order=field::Order::GM;}
    if(n==25)tap(168);
    if(n==31){
        good&=ui.residents.target==role && int(ain::people::town::castOrder[slot])==role;
        UE_LOG(LogTemp,Display,TEXT("AF_LAB_ROLE selected=%d expected=%d ok=%d"),ui.residents.target,role,int(good));
        Capture(TEXT("aflab-02-sculpt"),L);
    }
    if(n==33)drag(.0);
    // Exercise native encode/decode in memory. An unattended run never
    // invokes the system clipboard or reads pre-existing user data.
    if(n==34||n==36){
        tap(n==34?205:206);
        good&=ui.recipeRequest==(n==34?1:2);ui.recipeRequest=0;
        if(n==36){
            const FString data=FFieldFaceRecipe::Encode(ui.residents);
            const auto before=actor.form;
            auto verifyValues=[&]{
                for(int k=0;k<ain::afedit::count;++k)good&=before.delta[k]==actor.form.delta[k];
            };
            actor.resetForm();
            good&=FFieldFaceRecipe::Apply(ui.residents,data)==2;verifyValues();
            good&=FFieldFaceRecipe::Apply(ui.residents,data.Replace(TEXT("K03"),TEXT("A03")))==4;verifyValues();
            TSharedPtr<FJsonObject> copy;
            const auto reader=TJsonReaderFactory<>::Create(data);
            if(!FJsonSerializer::Deserialize(reader,copy)||!copy.IsValid()){good=false;Complete();return;}
            auto values=copy->GetObjectField(TEXT("values"));
            values->SetNumberField(TEXT("gonion"),3.4);
            values->SetNumberField(TEXT("shaft"),100.);
            FString bad;
            auto writer=TJsonWriterFactory<>::Create(&bad);
            good&=FJsonSerializer::Serialize(copy.ToSharedRef(),writer);
            good&=FFieldFaceRecipe::Apply(ui.residents,bad)==3;verifyValues();
            good&=FFieldFaceRecipe::Apply(ui.residents,TEXT("{}"))==3;verifyValues();
            UE_LOG(LogTemp,Display,TEXT("AF_RECIPE 50 values round trip, resident mismatch, partial and invalid input rejected, ok=%d"),int(good));
        }
    }
    if(n==37){
        good&=actor.form.value(role,0)==ain::afedit::rows[0].lo;
        Capture(TEXT("aflab-03-gonion"),L);
    }
    if(n==39)tap(56);
    if(n==53)Capture(TEXT("aflab-04-narrow"),L);
    if(n==55)c.order=field::Order::GM;
    if(n==60)tap(178);
    if(n==63){good&=!actor.form.active();tap(174);}
    if(n==68)Capture(TEXT("aflab-05-lashes"),L);
    if(n==70)tap(80);
    if(n==74)Capture(TEXT("aflab-06-light"),L);
    if(n==77)tap(169);
    if(n==82)tap(182);
    if(n==86)Capture(TEXT("aflab-07-directory"),L);
    if(n==88)tap(194);
    if(n==92)drag(1);
    if(n==96){
        good&=test.topic==3&&test.level==16;
        Capture(TEXT("aflab-08-path"),L);
    }
    if(n==98)tap(185);
    if(n==102){good&=test.reference;Capture(TEXT("aflab-09-path-ref"),L);}
    if(n==104)tap(182);
    if(n==107)tap(190);
    if(n==110)tap(203);
    if(n==113)tap(197);
    if(n==118){good&=test.topic==76;Capture(TEXT("aflab-10-cloth"),L);}
    if(n==120)tap(186);
    if(n==125){good&=test.paused;Capture(TEXT("aflab-11-step"),L);}
    if(n==127)tap(182);
    if(n==130)tap(191);
    if(n==133)tap(203);
    if(n==136)tap(201);
    if(n==141){good&=test.topic==100;Capture(TEXT("aflab-12-budget"),L);}
    if(n==143)tap(56);
    if(n==154)Capture(TEXT("aflab-13-restored"),L);
    if(n==158){
        good&=L.People.IsValid()&&L.People->Figures[slot+1].Visible&&!actor.form.active()&&!s.gmOpen;
        actor.restore();Complete();
    }
    return;
}

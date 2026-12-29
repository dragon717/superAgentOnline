// Clipboard access is confined to an explicit click in the desktop GM.
// A failed parse or a resident mismatch must leave every form untouched.
struct FFieldFaceRecipe {
    static FString Code(int role){
        return FString::Printf(TEXT("%c0%d"),role<4?'A':'K',role%4+1);
    }
    static FString Encode(const ain::portrait::Controls& actors){
        auto json=MakeShared<FJsonObject>();
        auto values=MakeShared<FJsonObject>();
        json->SetNumberField(TEXT("version"),1);
        json->SetStringField(TEXT("code"),Code(actors.target));
        for(int k=0;k<ain::afedit::count;k++){
            const auto& row=ain::afedit::rows[k];
            values->SetNumberField(UTF8_TO_TCHAR(row.id),actors.current().form.value(actors.target,k)/1000.);
        }
        json->SetObjectField(TEXT("values"),values);
        FString output;
        auto writer=TJsonWriterFactory<>::Create(&output);
        return FJsonSerializer::Serialize(json,writer)?output:FString();
    }
    static int Apply(ain::portrait::Controls& actors,const FString& text){
        if(text.IsEmpty()||text.Len()>65536)return 3;
        TSharedPtr<FJsonObject> json;
        auto reader=TJsonReaderFactory<>::Create(text);
        if(!FJsonSerializer::Deserialize(reader,json)||!json.IsValid())return 3;
        double version=0;FString code;
        const TSharedPtr<FJsonObject>* values=nullptr;
        if(!json->HasTypedField<EJson::Number>(TEXT("version"))||
           !json->TryGetNumberField(TEXT("version"),version)||version!=1||
           !json->TryGetStringField(TEXT("code"),code)||!json->TryGetObjectField(TEXT("values"),values)||
           !values||!values->IsValid()||(*values)->Values.Num()!=ain::afedit::count)return 3;
        if(code!=Code(actors.target))return 4;
        auto& state=actors.current();
        auto next=state.form;
        for(int k=0;k<ain::afedit::count;k++){
            const auto& row=ain::afedit::rows[k];
            FString key(UTF8_TO_TCHAR(row.id));double input=0;
            if(!(*values)->HasTypedField<EJson::Number>(key)||
               !(*values)->TryGetNumberField(key,input)||!FMath::IsFinite(input)||
               input<row.lo/1000.||input>row.hi/1000.)return 3;
            next.set(actors.target,k,FMath::RoundToInt(input*1000.));
        }
        state.form=next;++state.revision;return 2;
    }
    static void Dispatch(ain::play::Interface& ui,double seconds){
        auto request=ui.recipeRequest;
        ui.recipeRequest=0;
        if(ui.recipeMessage&&seconds>=ui.recipeUntil)ui.recipeMessage=0;
        if(!request)return;
        ui.recipeUntil=seconds+3.5;
        if(request==1){
            const FString data=Encode(ui.residents);
            if(!data.IsEmpty())FPlatformApplicationMisc::ClipboardCopy(*data);
            ui.recipeMessage=data.IsEmpty()?3:1;
        }else if(request==2){
            FString text;FPlatformApplicationMisc::ClipboardPaste(text);
            ui.recipeMessage=Apply(ui.residents,text);
        }
    }
};

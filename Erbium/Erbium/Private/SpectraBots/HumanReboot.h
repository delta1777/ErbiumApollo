#pragma once
// Included inside SpectraBots after the navigation and team helpers.
inline void UpdateBotNavigation(Bot&,float,bool,bool);
bool RestoreSquadPlayer(AFortPlayerControllerAthena*,FVector);
inline bool RestoreSquadBot(Bot&,FVector);

struct RescueCard {
    TWeakObjectPtr<AFortPlayerControllerAthena> Player;
    TWeakObjectPtr<AFortPlayerStateAthena> State;
    TWeakObjectPtr<AFortPlayerPawnAthena> Runner,LostPawn;
    TWeakObjectPtr<AActor> Chip,Van;
    TWeakObjectPtr<AFortPlayerControllerAthena> HumanRunner;
    double HumanUseStarted=0;
    float RunnerVitals=0;
    bool SpawnAttempted=false,HadChip=false;
    FVector Drop{};
    int Team=0,Place=0;
    double Expires=0,NextScan=0,LastUse=0,Progress=0,Best=1.e12,LastAdvance=0,ClaimUntil=0,LastGain=0,HeldUntil=0;
    double VanStarted=0,NextNear=0;bool VanWasFree=false;TWeakObjectPtr<AActor> Beside; // the game's own hold at the van began the reboot
    double ShowAt=0; // the card's own blueprint hides it when it is made
    int VanFails=0;double AvoidUntil=0,VanNear=1.e12;TWeakObjectPtr<AActor> Avoid; // a van nobody could get to
    TWeakObjectPtr<AFortPlayerPawnAthena> Held; // got nowhere on the way: the next teammate goes instead
    bool Collected=false,Done=false,OfBot=false;
    TWeakObjectPtr<AActor> MarkedVan;double NextVanMark=0;std::vector<std::pair<TWeakObjectPtr<AFortPlayerControllerAthena>,NeodymiumMapMarks::FId>> VanMarks;
    bool Rival=false; // of a squad without players: nobody sees that card, so only the server knows about it
};
inline std::vector<RescueCard> RescueCards;
struct UsedVan { TWeakObjectPtr<AActor> Actor; double Until; };
inline std::vector<UsedVan> UsedVans;
inline bool ConnectedSquadPlayer(AFortPlayerControllerAthena* PC){
    auto World=UWorld::GetWorld();
    auto Net=World?(UNetDriver*)World->NetDriver:nullptr;
    if(PC && Net)for(auto C:Net->ClientConnections)if(C && C->PlayerController==PC)return true;
    return false;
}
inline bool StandingRunner(Bot& B,int Team){
    auto Pawn=B.PawnRef.Get();
    return ApolloMatch::Participant(B.Eliminated,B.StarkGuard) && B.bLanded && B.State && !B.State->bActorIsBeingDestroyed &&
        B.State->TeamIndex==Team && Pawn && !Pawn->bActorIsBeingDestroyed &&
        !Pawn->IsDBNO() && Pawn->GetHealth()>0;
}
inline bool CanCarryHumanCard(AFortPlayerControllerAthena* PC,int Team){
    auto Pawn=PC?PC->MyFortPawn:nullptr;
    auto State=PC?(AFortPlayerStateAthena*)PC->PlayerState:nullptr;
    return State && State->TeamIndex==Team && Pawn && PC->Pawn==Pawn &&
        !Pawn->bActorIsBeingDestroyed && Pawn->GetHealth()>0 && !Pawn->IsDBNO();
}
inline bool SurvivingHumanForCard(AFortPlayerControllerAthena* Lost,int Team){
    auto World=UWorld::GetWorld();
    auto Net=World?(UNetDriver*)World->NetDriver:nullptr;
    if(Net)for(auto Connection:Net->ClientConnections)
        if(Connection && Connection->PlayerController!=Lost && CanCarryHumanCard(Connection->PlayerController,Team))return true;
    return false;
}
// Someone who can still come for the card: a knocked teammate may be revived first.
inline bool SquadLeft(AFortPlayerStateAthena* Lost,int Team){
    for(auto& B:Bots)if(ApolloMatch::Participant(B.Eliminated,B.StarkGuard) && B.State && B.State!=Lost && !B.State->bActorIsBeingDestroyed && B.State->TeamIndex==Team)return true;
    auto World=UWorld::GetWorld();auto Net=World?(UNetDriver*)World->NetDriver:nullptr;
    if(Net)for(auto C:Net->ClientConnections){
        auto PC=C?C->PlayerController:nullptr;auto PS=PC?(AFortPlayerStateAthena*)PC->PlayerState:nullptr;auto Pawn=PC?PC->MyFortPawn:nullptr;
        if(PS && PS!=Lost && PS->TeamIndex==Team && Pawn && !Pawn->bActorIsBeingDestroyed && Pawn->GetHealth()>0)return true;
    }
    return false;
}
inline Bot* LostBot(RescueCard& C){for(auto& B:Bots)if(B.State && B.State==C.State.Get())return &B;return nullptr;}
// Someone who dies in the air (before landing, off a glider or a fall) leaves the card on the ground below: the game's own
// card actor stays where it was made ("Failed to find ground to stop at", 19.01) and nobody could reach it.
inline FVector CardGround(FVector At,AActor* Lost){
    if(!std::isfinite(At.X) || !std::isfinite(At.Y) || !std::isfinite(At.Z))return At;
    auto Top=At;Top.Z+=20;auto Bottom=At;Bottom.Z-=60000;
    bool Hit=false;FVector Point{},Normal{};AActor* On=nullptr;
    auto Ignore=Bots.empty()?nullptr:Bots[0].Pawn;
    if(!ProbeGround(Ignore,Top,Bottom,20,Hit,Point,Normal,&On,Lost) || !Hit || At.Z-Point.Z<250)return At;
    Point.X=At.X;Point.Y=At.Y;
    FVector Ring[8]{};double Heights[8]{};int Count=0;
    for(int I=0;I<8;++I){
        auto From=Top;From.X+=float(cos(I*.785398)*700);From.Y+=float(sin(I*.785398)*700);auto To=From;To.Z=Bottom.Z;
        bool RingHit=false;FVector P{},N{};
        if(ProbeGround(Ignore,From,To,20,RingHit,P,N,nullptr,Lost) && RingHit){Ring[Count]=P;Heights[Count++]=P.Z;}
    }
    const int Beside=ApolloMatch::CardSpot(Point.Z,Heights,Count);
    char L[220];snprintf(L,sizeof(L),"reboot: died %.0f above the ground (%s), card moved down%s\n",At.Z-Point.Z,On?On->Class->Name.ToString().c_str():"terrain",Beside>=0?" and beside it, that was something tall":"");AppendBotLog(L);
    if(Beside>=0)Point=Ring[Beside];
    Point.Z+=90;return Point;
}
// Notes how many reboot vans the island has: 19.01 had none until DefaultRebootMachineHotfix was set (FortGameMode.cpp).
inline void WatchVans(){
    if(VersionInfo.FortniteVersion<8.30)return;
    static UWorld* Of=nullptr;static double Next=0;static int Looks=0,Last=-1;
    auto World=UWorld::GetWorld();if(!World)return;
    const double Now=double(GetTickCount64());
    if(Of!=World){Of=World;Looks=0;Last=-1;Next=0;}
    if(Now<Next || Looks>=30)return;
    Next=Now+3000;++Looks;
    const UClass* Type=FindClass("BuildingGameplayActorSpawnMachine");if(!Type)return;
    TArray<AActor*> Vans{};UGameplayStatics::GetAllActorsOfClass(World,Type,&Vans);const int Count=Vans.Num();Vans.Free();
    if(Count==Last)return;
    Last=Count;
    char L[80];snprintf(L,sizeof(L),"vans: %d on the island\n",Count);AppendBotLog(L);
}
inline bool RememberBotCard(Bot& B){
    if(!B.State || !ApolloMatch::DropsCard(float(VersionInfo.FortniteVersion),TeamKnocksEnabled() && !PlaygroundMatch(),B.StarkGuard,SquadLeft(B.State,B.State->TeamIndex)))return false;
    for(auto& C:RescueCards)if(!C.Done && C.State.Get()==B.State)return true;
    RescueCard C;
    C.OfBot=true;C.Rival=!OnHumanTeam(B.State);C.Player=B.Controller;C.State=B.State;C.LostPawn=B.Pawn;C.Team=B.State->TeamIndex;
    C.Drop=B.Pawn && !B.Pawn->bActorIsBeingDestroyed?B.Pawn->K2_GetActorLocation():B.LastPos;
    C.Drop=CardGround(C.Drop,(AActor*)B.Pawn);
    C.Expires=UGameplayStatics::GetTimeSeconds(UWorld::GetWorld())+90.;
    RescueCards.push_back(C);
    if(!C.Rival)AppendBotLog("reboot: bot teammate's card dropped, waiting for pickup\n");
    return true;
}
// The player who came back is still a spectator for their own game: the banner of the watched player stays and, half a
// second later, the death screen takes the controls (AthenaGameOverWidget, 13.40). The server's own state is right by
// then. Tried in a match (R119, R120): resetting DeathInfo, clearing the death screen, clearing the spectator flags and
// ClientGotoState(Playing) change nothing; ClientRestart after that screen has opened gives the controls back.
struct Returned{TWeakObjectPtr<AFortPlayerControllerAthena> PC;ULONGLONG At;};
inline std::vector<Returned> ReturnedPlayers;
inline bool RestoreCardOwner(RescueCard& C,FVector At){
    if(C.OfBot){auto B=LostBot(C);return B && RestoreSquadBot(*B,At);}
    if(!ConnectedSquadPlayer(C.Player.Get()) || !RestoreSquadPlayer(C.Player.Get(),At))return false;
    ReturnedPlayers.push_back({C.Player,GetTickCount64()+1000});return true;
}
// One use of a van brings back everyone whose card the squad carries.
inline bool UseVan(RescueCard& Card,FVector At,double Now){
    int Back=0;
    for(auto& C:RescueCards)if(!C.Done && C.Collected && C.Team==Card.Team){
        auto Spot=At;Spot.X+=float(Back)*110.f;
        if(RestoreCardOwner(C,Spot)){C.Done=true;++Back;}
    }
    if(Back){UsedVans.push_back({Card.Van,Now+120.});char L[80];snprintf(L,sizeof(L),"reboot: van brought back %d squad members\n",Back);AppendBotLog(L);}
    return Back>0;
}
inline bool RememberHumanCard(AFortPlayerControllerAthena* PC,int Place){
    if(!ApolloMatch::CardSeason(float(VersionInfo.FortniteVersion)) || !TeamKnocksEnabled() ||
       PlaygroundMatch() || !ConnectedSquadPlayer(PC))return false;
    auto PS=(AFortPlayerStateAthena*)PC->PlayerState;
    if(!PS || PS->TeamIndex<2)return false;
    for(auto& C:RescueCards)if(!C.Done && C.Player.Get()==PC)return true;
    auto Pawn=PC->MyFortPawn;
    if(!Pawn || Pawn->bActorIsBeingDestroyed)return false;
    if(SquadLeft(PS,PS->TeamIndex)){
        RescueCard C;
        C.Player=PC;C.State=PS;C.LostPawn=Pawn;C.Team=PS->TeamIndex;C.Drop=CardGround(Pawn->K2_GetActorLocation(),(AActor*)Pawn);C.Place=Place;
        C.Expires=UGameplayStatics::GetTimeSeconds(UWorld::GetWorld())+90.;
        RescueCards.push_back(C);
        AppendBotLog("reboot: squad card dropped, waiting for pickup\n");
        return true;
    }
    return false;
}
inline bool AvailableVan(AActor* Van,double Now){
    if(!Van || Van->bActorIsBeingDestroyed)return false;
    auto Off=Van->GetOffset("SpawnMachineState");
    if(Off!=uint32(-1) && GetFromOffset<uint8>(Van,Off)>1)return false;
    for(auto& V:UsedVans)if(V.Actor.Get()==Van && V.Until>Now)return false;
    return true;
}
// The vans of the island, looked up once every five seconds for everybody.
inline const std::vector<TWeakObjectPtr<AActor>>& IslandVans(){
    static std::vector<TWeakObjectPtr<AActor>> Vans;static UWorld* Of=nullptr;static ULONGLONG Next=0;
    auto World=UWorld::GetWorld();const auto Now=GetTickCount64();
    if(Of!=World || Now>=Next){
        Of=World;Next=Now+5000;Vans.clear();
        if(auto Type=World?FindClass("BuildingGameplayActorSpawnMachine"):nullptr){
            TArray<AActor*> Found{};UGameplayStatics::GetAllActorsOfClass(World,Type,&Found);
            for(auto Van:Found)if(Van && !Van->bActorIsBeingDestroyed)Vans.emplace_back(Van);
            Found.Free();
        }
    }
    return Vans;
}
inline int VanState(AActor* Van){
    auto Off=Van && !Van->bActorIsBeingDestroyed?Van->GetOffset("SpawnMachineState"):uint32(-1);
    return Off==uint32(-1)?-1:int(GetFromOffset<uint8>(Van,Off));
}
inline const UClass* RescueChipClass(){
    if(auto Type=FindClass("BuildingActorGameplaySpawnChip"))return Type;
    return FindClass("BuildingGameplayActorSpawnChip");
}
// The blueprint has the card's mesh and marker; the native class alone would be an invisible actor.
inline const UClass* RescueCardBlueprint(const UClass* Native){
    static const UClass* Found=nullptr;static bool Tried=false;
    if(Tried)return Found?Found:Native;
    Tried=true;
    for(auto Name:{"BGA_Athena_SCMachine_Pickup_C","BGA_Athena_SpawnChip_C","Athena_SpawnChip_C","BGA_Athena_ResurrectionChip_C"})
        if(auto Type=FindClass(Name);Type && MapEditorChildOf(Type,Native)){Found=Type;break;}
    if(!Found){
        auto Type=(const UClass*)LoadBotAsset(L"/Game/Athena/Items/EnvironmentalItems/SCMachine/BGA_Athena_SCMachine_Pickup.BGA_Athena_SCMachine_Pickup_C",UClass::StaticClass());
        if(Type && MapEditorChildOf(Type,Native))Found=Type;
    }
    AppendBotLog(Found?("reboot: card blueprint "+Found->Name.ToString()+"\n").c_str():"reboot: card blueprint not found, the card has no model\n");
    return Found?Found:Native;
}
// What the squad list shows beside an eliminated player.
inline void ShowCardState(AFortPlayerStateAthena* State,bool Available,FVector At,double Expires){
    if(!State || State->bActorIsBeingDestroyed)return;
    auto Off=State->GetOffset("ResurrectionChipAvailable");auto Type=FindStruct("FortResurrectionData");
    if(Off==uint32(-1) || !Type)return;
    auto Data=(uint8*)State+Off;
    if(auto O=Type->GetOffset("bResurrectionChipAvailable");O!=uint32(-1))GetFromOffset<bool>(Data,O)=Available;
    if(auto O=Type->GetOffset("ResurrectionExpirationTime");O!=uint32(-1))GetFromOffset<float>(Data,O)=Available?float(Expires):0.f;
    if(auto O=Type->GetOffset("ResurrectionExpirationLength");O!=uint32(-1))GetFromOffset<float>(Data,O)=Available?90.f:0.f;
    if(auto O=Type->GetOffset("WorldLocation");O!=uint32(-1))GetFromOffset<FVector>(Data,O)=At;
    State->ForceNetUpdate();
}
// How far beyond the current and the next circle a point is; negative inside, or when there is no circle yet.
inline void OutsideCircles(const FVector& At,double& Current,double& Next){
    Current=Next=-1;
    auto World=UWorld::GetWorld();auto GS=World?(AFortGameStateAthena*)World->GameState:nullptr;
    auto Z=GS && GS->HasSafeZoneIndicator()?(AFortSafeZoneIndicator*)GS->SafeZoneIndicator:nullptr;
    if(!Z || Z->bActorIsBeingDestroyed || !Z->HasNextCenter() || !Z->HasNextRadius() || !std::isfinite(Z->NextRadius) || Z->NextRadius<100)return;
    Next=FlatDistance(At,Z->NextCenter)-Z->NextRadius;
    if(MatchCircle()>=1)Current=LateGameStormEdge(Z,At,float(UGameplayStatics::GetTimeSeconds(World)));
}
// The van the player stands at, whichever one a bot would have chosen (that choice looks at the storm too).
inline void FindVanBeside(RescueCard& C,FVector P,double Now){
    if(Now<C.NextNear)return;
    C.NextNear=Now+.25;
    AActor* Near=nullptr;double Best=500;
    for(auto& Ref:IslandVans())if(auto Van=Ref.Get();Van && !Van->bActorIsBeingDestroyed && fabs(Van->K2_GetActorLocation().Z-P.Z)<=300)
        if(const double D=FlatDistance(P,Van->K2_GetActorLocation());D<Best){Best=D;Near=Van;}
    if(Near!=C.Beside.Get()){
        C.Beside=Near;C.VanWasFree=false;C.VanStarted=0;
        if(Near){char L[96];snprintf(L,sizeof(L),"reboot: the carrier is at a van, %.0f away, state %d\n",Best,VanState(Near));AppendBotLog(L);}
    }
    if(Near && AvailableVan(Near,Now))C.VanWasFree=true;
}
inline void FindRescueActor(RescueCard& C,FVector P,double Now){
    if(Now<C.NextScan)return;
    C.NextScan=Now+2;
    if(!C.Collected){
        auto Type=RescueChipClass();if(!Type)return;
        TArray<AActor*> Actors{};UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(),Type,&Actors);
        for(auto Actor:Actors)if(Actor && !Actor->bActorIsBeingDestroyed){
            auto Off=Actor->GetOffset("OwnerPlayerState");
            if(Off!=uint32(-1) && GetFromOffset<AFortPlayerStateAthena*>(Actor,Off)==C.State.Get()){C.Chip=Actor;C.Drop=Actor->K2_GetActorLocation();break;}
        }
        Actors.Free();return;
    }
    double Best=1.e12;const auto& Vans=IslandVans();
    for(auto& Ref:Vans){
        auto Actor=Ref.Get();
        if(AvailableVan(Actor,Now)){
            const auto At=Actor->K2_GetActorLocation();double Now1,Next1;OutsideCircles(At,Now1,Next1);
            auto D=ApolloMatch::VanScore(FlatDistance(P,At),Now1,Next1);
            if(Now<C.AvoidUntil && Actor==C.Avoid.Get())D+=1.e6;
            if(D<Best){Best=D;C.Van=Actor;}
        }
    }
    if(!C.Van.Get()){static int Told=0;if(Told++<6){char L[120];snprintf(L,sizeof(L),"reboot: no free van found, %d vans on the map\n",int(Vans.size()));AppendBotLog(L);}}
}
inline void DescribeCardParts(AActor* Chip){
    if(!DevWalks())return;
    auto Flag=[&](UObject* Of,const char* Name)->int{
        auto Off=Of->GetOffset(Name);auto Prop=Of->GetProperty(Name);
        return Off==uint32(-1) || !Prop?-1:int((GetFromOffset<uint8>(Of,Off)&Prop->GetFieldMask())!=0);
    };
    char L[400];
    int Parts=0;
    for(int I=0;I<TUObjectArray::Num() && Parts<24;++I){
        auto O=(UObject*)TUObjectArray::GetObjectByIndex(I);if(!O || O->Outer!=(UObject*)Chip)continue;
        ++Parts;std::string Mesh="-";
        for(auto Field:{"StaticMesh","SkeletalMesh","Template","Asset"})if(auto Off=O->GetOffset(Field);Off!=uint32(-1))if(auto M=GetFromOffset<UObject*>(O,Off)){Mesh=M->Name.ToString().c_str();break;}
        FVector At{},Size{};if(auto Off=O->GetOffset("RelativeLocation");Off!=uint32(-1))At=GetFromOffset<FVector>(O,Off);if(auto Off=O->GetOffset("RelativeScale3D");Off!=uint32(-1))Size=GetFromOffset<FVector>(O,Off);
        snprintf(L,sizeof(L),"card part %s (%s) mesh=%s visible=%d hiddenInGame=%d at=%.0f,%.0f,%.0f scale=%.2f\n",O->Name.ToString().c_str(),O->Class->Name.ToString().c_str(),Mesh.c_str(),Flag(O,"bVisible"),Flag(O,"bHiddenInGame"),At.X,At.Y,At.Z,Size.X);AppendBotLog(L);
    }
}
// Once per match in the log: what the card on the ground is made of and how it goes to the players.
inline void DescribeCard(AActor* Chip,const char* When){
    auto Flag=[&](UObject* Of,const char* Name)->int{
        auto Off=Of->GetOffset(Name);auto Prop=Of->GetProperty(Name);
        return Off==uint32(-1) || !Prop?-1:int((GetFromOffset<uint8>(Of,Off)&Prop->GetFieldMask())!=0);
    };
    auto Byte=[&](const char* Name)->int{auto Off=Chip->GetOffset(Name);return Off==uint32(-1)?-1:int(GetFromOffset<uint8>(Chip,Off));};
    auto Cull=Chip->GetOffset("NetCullDistanceSquared");
    char L[400];snprintf(L,sizeof(L),"card %s: replicates=%d hidden=%d role=%d remote=%d dormancy=%d alwaysRelevant=%d onlyOwner=%d cull=%.0f\n",When,
        Flag(Chip,"bReplicates"),Flag(Chip,"bHidden"),Byte("Role"),Byte("RemoteRole"),Byte("NetDormancy"),Flag(Chip,"bAlwaysRelevant"),Flag(Chip,"bOnlyRelevantToOwner"),
        Cull==uint32(-1)?-1.:sqrt(double(GetFromOffset<float>(Chip,Cull))));AppendBotLog(L);
    static bool Listed=false;if(Listed)return;Listed=true;
    for(const UClass* C=Chip->Class;C;C=(const UClass*)C->GetSuper()){
        const std::string Name=C->Name.ToString().c_str();if(Name=="BuildingGameplayActor" || Name=="BuildingActor" || Name=="Actor")break;
        std::string Text="card class "+Name+" fields:";
        for(auto F=C->GetChildProperties();F;F=F->FField_GetNext())Text+=" "+std::string(F->FField_GetName().ToString().c_str());
        Text+=" | functions:";
        for(const UField* F=C->GetChildren();F;F=F->GetNext())Text+=" "+std::string(F->Name.ToString().c_str());
        AppendBotLog((Text.substr(0,3000)+"\n").c_str());
    }
    DescribeCardParts(Chip);
}
// The card's blueprint dies in its own BeginPlay when it is made here: it marks itself killed, hides and turns its
// collision off, all before the first replication. Taken back in the same frame, so its own timer shows it to the team.
inline int CardBit(AActor* Chip,const char* Name){
    auto Off=Chip->GetOffset(Name);auto Prop=Chip->GetProperty(Name);
    return Off==uint32(-1) || !Prop?-1:int((GetFromOffset<uint8>(Chip,Off)&Prop->GetFieldMask())!=0);
}
inline void CallCardBool(AActor* Chip,const char* Name,bool On){
    if(auto Fn=Chip->GetFunction(Name)){std::vector<uint8> Params((std::max)(Fn->GetParamsNamed().Size,uint32(8)),0);Params[0]=uint8(On);Chip->ProcessEvent(Fn,Params.data());}
}
inline bool ReviveCard(AActor* Chip,const char* When){
    const int Hidden=CardBit(Chip,"bHidden"),Kill=CardBit(Chip,"HideAndKill"),Pending=CardBit(Chip,"IsPendingKill"),Shown=CardBit(Chip,"UnHide");
    auto Length=Chip->GetOffset("ChipExpirationLength"),Team=Chip->GetOffset("OwnerTeam");
    char L[260];snprintf(L,sizeof(L),"reboot: card %s: hidden=%d UnHide=%d HideAndKill=%d IsPendingKill=%d length=%.1f team=%d\n",When,Hidden,Shown,Kill,Pending,
        Length==uint32(-1)?-1.:double(GetFromOffset<float>(Chip,Length)),Team==uint32(-1)?-1:int(GetFromOffset<uint8>(Chip,Team)));AppendBotLog(L);
    if(Hidden!=1 && Kill!=1 && Pending!=1)return false;
    if(auto Flush=Chip->GetFunction("FlushNetDormancy"))Chip->ProcessEvent(Flush,nullptr);
    for(auto Name:{"HideAndKill","IsPendingKill","IsDelayingDeath"})if(auto Prop=Chip->GetProperty(Name))if(auto Off=Chip->GetOffset(Name);Off!=uint32(-1))
        GetFromOffset<uint8>(Chip,Off)&=uint8(~Prop->GetFieldMask());
    if(auto Life=Chip->GetFunction("SetLifeSpan"))Chip->Call<void>(Life,0.f);
    CallCardBool(Chip,"SetActorHiddenInGame",false);CallCardBool(Chip,"SetActorEnableCollision",true);
    return true;
}
// Dying in BeginPlay also takes the card off the list of actors sent to the players: the server had it, no game did.
// Switching replication off and on puts it back.
inline void ClearCardFlag(AActor* Chip,const char* Name){
    if(auto Prop=Chip->GetProperty(Name))if(auto Off=Chip->GetOffset(Name);Off!=uint32(-1))GetFromOffset<uint8>(Chip,Off)&=uint8(~Prop->GetFieldMask());
}
inline void SendCard(AActor* Chip,AActor* To){
    auto Dorm=Chip->GetOffset("NetDormancy"),Cull=Chip->GetOffset("NetCullDistanceSquared"),Own=Chip->GetOffset("Owner");
    auto Owner=Own==uint32(-1)?nullptr:GetFromOffset<UObject*>(Chip,Own);
    char L[300];snprintf(L,sizeof(L),"reboot: card is sent again (tornOff=%d replicates=%d dormancy=%d onlyOwner=%d ownerRelevancy=%d always=%d cull=%.0f owner=%s to=%s)\n",
        CardBit(Chip,"bTearOff"),CardBit(Chip,"bReplicates"),Dorm==uint32(-1)?-1:int(GetFromOffset<uint8>(Chip,Dorm)),CardBit(Chip,"bOnlyRelevantToOwner"),CardBit(Chip,"bNetUseOwnerRelevancy"),
        CardBit(Chip,"bAlwaysRelevant"),Cull==uint32(-1)?-1.f:GetFromOffset<float>(Chip,Cull),Owner?Owner->Name.ToString().c_str():"none",To?((UObject*)To)->Name.ToString().c_str():"none");AppendBotLog(L);
    CallCardBool(Chip,"SetReplicates",false);
    for(auto Name:{"bTearOff","bOnlyRelevantToOwner","bNetUseOwnerRelevancy"})ClearCardFlag(Chip,Name);
    if(auto Set=Chip->GetFunction("SetOwner"))Chip->Call<void>(Set,To);
    Chip->bAlwaysRelevant=true;
    CallCardBool(Chip,"SetReplicates",true);
    Chip->bReplicates=true;
    Chip->SetNetDormancy(1);Chip->FlushNetDormancy(); // awake, like the consumables on the ground
    Chip->ForceNetUpdate();
}
inline AActor* CardReceiver(int Team){
    auto Net=UWorld::GetWorld()?(UNetDriver*)UWorld::GetWorld()->NetDriver:nullptr;if(!Net)return nullptr;
    for(auto Connection:Net->ClientConnections)if(auto PC=Connection?Connection->PlayerController:nullptr)
        if(auto PS=(AFortPlayerStateAthena*)PC->PlayerState;PS && PS->TeamIndex==Team)return (AActor*)PC;
    return nullptr;
}
inline void UncoverCard(AActor* Chip){
    ReviveCard(Chip,"after a moment");
    {static int Told=0;if(Told++<1){auto At=Chip->K2_GetActorLocation();char L[120];snprintf(L,sizeof(L),"card now at %.0f,%.0f,%.0f\n",At.X,At.Y,At.Z);AppendBotLog(L);DescribeCardParts(Chip);}}
    if(auto Off=Chip->GetOffset("UnHide");Off!=uint32(-1) && !GetFromOffset<uint8>(Chip,Off)){
        if(auto Flush=Chip->GetFunction("FlushNetDormancy"))Chip->ProcessEvent(Flush,nullptr);
        GetFromOffset<uint8>(Chip,Off)=1; // an integer in the blueprint, not a flag
        if(auto Rep=Chip->GetFunction("OnRep_UnHide"))if(Rep->GetParamsNamed().Size==0)Chip->ProcessEvent(Rep,nullptr);
        AppendBotLog("reboot: card's own timer did not show it, shown by the server\n");
    }
    Chip->ForceNetUpdate();
}
// The game keeps "who is in which team" in a table of its own on the game state. A real match fills it from the login, so on
// this server every row is free, and the card, which asks it whether anyone of the team is left, takes the team for wiped
// out and removes itself before it is ever sent to a player. For the moment of the card's own check the table holds the
// real team; it is put back right after. The game looks the row up by an id of its own (5 for team 3), so every row does.
struct ShownTeam{
    ApolloMatch::TeamTable* Slot=nullptr;ApolloMatch::TeamTable Before{};
    std::vector<TWeakObjectPtr<AFortPlayerStateAthena>> Members;std::vector<ApolloMatch::TeamRow> Rows;std::vector<unsigned> Used;
    explicit ShownTeam(int Team){
        auto World=UWorld::GetWorld();auto GS=World?(UObject*)World->GameState:nullptr;
        const auto Roster=GS?GS->GetOffset("GameMemberInfoArray"):uint32(-1);
        const unsigned Off=Roster==uint32(-1)?0:ApolloMatch::FindTeamTable((const unsigned char*)GS,Roster);
        char L[160];
        if(!Off){snprintf(L,sizeof(L),"reboot: no team table found (roster at 0x%x)\n",Roster);AppendBotLog(L);return;}
        auto At=(ApolloMatch::TeamTable*)((unsigned char*)GS+Off);
        if(At->NumFree!=At->Num){snprintf(L,sizeof(L),"reboot: the game fills its team table itself (%d of %d rows)\n",At->Num-At->NumFree,At->Num);AppendBotLog(L);return;}
        TArray<AActor*> All{};UGameplayStatics::GetAllActorsOfClass(World,AFortPlayerStateAthena::StaticClass(),&All);
        for(auto A:All)if(A && !A->bActorIsBeingDestroyed && ((AFortPlayerStateAthena*)A)->TeamIndex==Team)Members.push_back(TWeakObjectPtr<AFortPlayerStateAthena>((AFortPlayerStateAthena*)A));
        All.Free();if(Members.empty())return;
        Rows.assign(256,ApolloMatch::TeamRow{Members.data(),int(Members.size()),int(Members.size())});Used.assign(8,~0u);
        Before=*At;Slot=At;
        ApolloMatch::TeamTable Own{};Own.Data=Rows.data();Own.Num=Own.Max=Own.Bits=Own.MaxBits=256;Own.More=Used.data();Own.FirstFree=-1;
        for(auto& Word:Own.Used)Word=~0u;
        *Slot=Own;
        snprintf(L,sizeof(L),"reboot: the card sees team %d, %d members (table at 0x%x)\n",Team,int(Members.size()),Off);AppendBotLog(L);
    }
    ~ShownTeam(){if(Slot)*Slot=Before;}
    ShownTeam(const ShownTeam&)=delete;ShownTeam& operator=(const ShownTeam&)=delete;
};
// Cards are not sent to players like other things: the game puts a card on its squad's own list, and takes it off again, but
// both only when the fallen player has a connection. A bot has none, so its card was never sent and nobody saw it (17.50).
// While a bot's card exists, asking the bot's player state for its connection therefore gives the human teammate's. It has
// to stay so until the card is gone, or the destroyed card would be left on the list. Not while the server sends its data:
// the player state itself must not pass for the teammate's own (the teammate got the end-of-match screen that way).
struct LentConnection{TWeakObjectPtr<AFortPlayerStateAthena> State;TWeakObjectPtr<UObject> To;};
inline std::vector<LentConnection> LentConnections;
inline bool Replicating=false;
inline UObject* (*OwnConnection)(AActor*)=nullptr;
inline UObject* CardConnection(AActor* State){
    auto Own=OwnConnection(State);if(Own || Replicating)return Own;
    for(auto& L:LentConnections)if((AActor*)L.State.Get()==State)return L.To.Get();
    return nullptr;
}
// The virtual getter asks its owner through its own slot, which tells it from every other one: mov rcx,[rcx+Owner] ... jmp [rax+slot].
inline uint32 FindConnectionSlot(AFortPlayerStateAthena* State){
    const auto Owner=State->GetOffset("Owner");if(Owner==uint32(-1))return 0;
    auto Readable=[](const void* P){MEMORY_BASIC_INFORMATION M{};return VirtualQuery(P,&M,sizeof(M)) && M.State==MEM_COMMIT && !(M.Protect&(PAGE_NOACCESS|PAGE_GUARD));};
    uint32 Found=0;
    for(uint32 I=0x40;I<0x100;++I){
        auto F=(const unsigned char*)State->Vft[I];if(!F || !Readable(F) || !Readable(F+64))continue;
        if(ApolloMatch::AsksOwnerThroughSlot(F,64,Owner,I*8))Found=I;
    }
    return Found;
}
inline UObject* HumanConnection(int Team){
    auto Net=UWorld::GetWorld()?(UNetDriver*)UWorld::GetWorld()->NetDriver:nullptr;if(!Net)return nullptr;
    for(auto Connection:Net->ClientConnections)if(auto PC=Connection?Connection->PlayerController:nullptr)
        if(auto PS=(AFortPlayerStateAthena*)PC->PlayerState;PS && PS->TeamIndex==Team)return (UObject*)Connection;
    return nullptr;
}
// The squad's list is only sent when the squad has more than one connected player. A human with bots is the only one, so
// nothing on it ever went out. From one player on is enough (same code on 17.50 and 19.01: cmp [node+0x60],1; jle).
inline void ServeSquadOfOne(){
    static bool Done=false;if(Done)return;Done=true;
    auto At=Memcury::Scanner::FindPattern("83 79 60 01 48 8B D9 0F 8E ? ? 00 00 44 8B B9 90 00 00 00 48 8D B1 88 00 00 00",false).Get();
    if(At)Utils::Patch<uint8_t>(At+3,0);
    AppendBotLog(At?"reboot: the squad's list goes out to a single human too\n":"reboot: the squad's list check was not found on this build\n");
}
inline void ReturnConnection(RescueCard& Card){
    auto State=Card.State.Get();
    std::erase_if(LentConnections,[&](auto& L){auto S=L.State.Get();return !S || S==State;});
}
inline void LendConnection(RescueCard& Card){
    auto State=Card.State.Get();if(!State || ConnectedSquadPlayer(Card.Player.Get()))return;
    auto To=HumanConnection(State->TeamIndex);if(!To)return; // a team of bots only: nobody to show the card to
    static uint32 Slot=0;static bool Looked=false;static void* Hooked=nullptr;
    if(!Looked){Looked=true;Slot=FindConnectionSlot(State);
        char L[120];snprintf(L,sizeof(L),"reboot: connection getter at slot 0x%x\n",Slot*8);AppendBotLog(L);}
    if(!Slot)return;
    if(!Hooked){Hooked=State->Vft;OwnConnection=(UObject*(*)(AActor*))State->Vft[Slot];Utils::_HookVT((void**)State->Vft,Slot,(void*)CardConnection);}
    if(Hooked!=(void*)State->Vft)return;
    ServeSquadOfOne();
    ReturnConnection(Card);LentConnections.push_back({TWeakObjectPtr<AFortPlayerStateAthena>(State),TWeakObjectPtr<UObject>(To)});
    AppendBotLog("reboot: the bot's card goes out over the teammate's connection\n");
}
// The card copies the squad number while it is made; the game's list goes by the one the human joined with.
struct JoinedSquad{
    AFortPlayerStateAthena* State=nullptr;uint8 Before=0;
    explicit JoinedSquad(AFortPlayerStateAthena* S){
        if(!S->HasSquadId())return;
        auto PC=(AFortPlayerControllerAthena*)CardReceiver(S->TeamIndex);auto Human=PC?PC->PlayerState:nullptr;
        auto At=Human?NeodymiumJoinedSquads.find(Human):NeodymiumJoinedSquads.end();
        if(At==NeodymiumJoinedSquads.end() || !At->second || At->second==S->SquadId)return;
        char L[120];snprintf(L,sizeof(L),"reboot: the card goes to squad %d, the server's number is %d\n",int(At->second),int(uint8(S->SquadId)));AppendBotLog(L);
        State=S;Before=S->SquadId;S->SquadId=At->second;
    }
    ~JoinedSquad(){if(State)State->SquadId=Before;}
    JoinedSquad(const JoinedSquad&)=delete;JoinedSquad& operator=(const JoinedSquad&)=delete;
};
inline AActor* SpawnApolloCard(RescueCard& Card){
    auto Type=RescueChipClass();
    auto Owner=Card.Player.Get();
    auto State=Card.State.Get();
    if(!Type || !Owner || !State){
        AppendBotLog("reboot: could not resolve the card actor or owner\n");
        return nullptr;
    }
    Type=RescueCardBlueprint(Type);
    const FTransform Transform(Card.Drop+FVector{0,0,30},FRotator{});
    auto Chip=UGameplayStatics::BeginDeferredActorSpawnFromClass(UWorld::GetWorld(),Type,Transform,1,(AActor*)Owner);
    if(!Chip){AppendBotLog("reboot: card actor failed to spawn\n");return nullptr;}
    auto StateOffset=Chip->GetOffset("OwnerPlayerState");
    auto ControllerOffset=Chip->GetOffset("OwnerPlayerController");
    if(StateOffset!=uint32(-1))GetFromOffset<AFortPlayerStateAthena*>(Chip,StateOffset)=State;
    if(ControllerOffset!=uint32(-1))GetFromOffset<AFortPlayerControllerAthena*>(Chip,ControllerOffset)=Owner;
    // The card shows itself, and lets itself be picked up, only for this team. Left empty, every player saw nothing.
    if(auto Team=Chip->GetOffset("OwnerTeam");Team!=uint32(-1))GetFromOffset<uint8>(Chip,Team)=uint8(State->TeamIndex);
    if(auto Length=Chip->GetOffset("ChipExpirationLength");Length!=uint32(-1) && GetFromOffset<float>(Chip,Length)<90.f)GetFromOffset<float>(Chip,Length)=90.f;
    auto SquadOffset=Chip->GetOffset("SquadId");
    if(SquadOffset!=uint32(-1) && State->HasSquadId())GetFromOffset<uint8>(Chip,SquadOffset)=State->SquadId;
    if(auto Rep=Chip->GetOffset("RebootCardReplicatedState");Rep!=uint32(-1))if(auto Data=FindStruct("RebootCardReplicatedState")){
        if(auto O=Data->GetOffset("ChipExpirationServerStartTime");O!=uint32(-1))GetFromOffset<float>((uint8*)Chip+Rep,O)=float(Card.Expires-90.);
        if(auto O=Data->GetOffset("PlayerState");O!=uint32(-1))GetFromOffset<AFortPlayerStateAthena*>((uint8*)Chip+Rep,O)=State;
    }
    auto Indicator=Chip->GetOffset("IndicatorClass");
    if(Indicator!=uint32(-1) && !GetFromOffset<const UClass*>(Chip,Indicator))
        if(auto Class=FindClass("RebootCardIndicator_C"))GetFromOffset<const UClass*>(Chip,Indicator)=Class;
    DescribeCard(Chip,"made");
    // The card asks in its own BeginPlay whether its owner has disconnected or the whole team is gone, and if so removes
    // itself: hidden, no collision, never sent to a player (17.50). A bot has no connection, so the game marks it that way.
    {char L[200];snprintf(L,sizeof(L),"reboot: owner disconnected=%d at 0x%x\n",CardBit((AActor*)State,"bIsDisconnected"),State->GetOffset("bIsDisconnected"));AppendBotLog(L);}
    ClearCardFlag((AActor*)State,"bIsDisconnected");
    LendConnection(Card);
    {ShownTeam Shown(State->TeamIndex);JoinedSquad Joined(State);Chip=UGameplayStatics::FinishSpawningActor(Chip,Transform);}
    if(Chip){
        Chip->bReplicates=true;Chip->ForceNetUpdate();
        DescribeCard(Chip,"finished");const bool Killed=CardBit(Chip,"HideAndKill")==1;if(Killed)ReviveCard(Chip,"just made");else AppendBotLog("reboot: the card stays by its own check\n");if(Killed)SendCard(Chip,CardReceiver(State->TeamIndex));
        char L[160];snprintf(L,sizeof(L),"reboot: card on the ground (%s) at %.0f,%.0f,%.0f\n",Chip->Class->Name.ToString().c_str(),Card.Drop.X,Card.Drop.Y,Card.Drop.Z);AppendBotLog(L);
        static UWorld* Counted=nullptr; // once per match: without vans on the server a card is useless
        if(Counted!=UWorld::GetWorld())if(auto Machine=FindClass("BuildingGameplayActorSpawnMachine")){
            Counted=UWorld::GetWorld();TArray<AActor*> Vans{};UGameplayStatics::GetAllActorsOfClass(Counted,Machine,&Vans);
            snprintf(L,sizeof(L),"reboot: %d vans on the map%s%s\n",Vans.Num(),Vans.Num()?", ":"",Vans.Num()?Vans[0]->Class->Name.ToString().c_str():"");AppendBotLog(L);
            Vans.Free();
        }
    }
    return Chip;
}
// A card on its way out. Destroyed at once it stayed on the player's screen for seconds; the card's own event hides it there right
// away, and the server's copy goes a little later. The bot's lent connection must last until then: the game takes the card off
// the squad's list of sent actors only for a player who has one.
struct LeavingCard{TWeakObjectPtr<AActor> Chip;TWeakObjectPtr<AFortPlayerStateAthena> State;double ListAt=0,GoneAt=0;};
inline std::vector<LeavingCard> LeavingCards;
inline bool HideCard(AActor* Chip){
    auto Prop=Chip->GetProperty("HideAndKill");auto Off=Chip->GetOffset("HideAndKill");
    if(!Prop || Off==uint32(-1))return false;
    Chip->FlushNetDormancy();
    if(auto Event=Chip->GetFunction("OnDestroyPickup");Event && Event->GetParamsNamed().Size==0)Chip->ProcessEvent(Event,nullptr);
    if(Chip->bActorIsBeingDestroyed)return true;
    if(!(GetFromOffset<uint8>(Chip,Off)&Prop->GetFieldMask())){
        GetFromOffset<uint8>(Chip,Off)|=Prop->GetFieldMask();
        if(auto Rep=Chip->GetFunction("OnRep_HideAndKill");Rep && Rep->GetParamsNamed().Size==0)Chip->ProcessEvent(Rep,nullptr);
    }
    if(!Chip->bActorIsBeingDestroyed)Chip->ForceNetUpdate();
    static int Told=0;if(Told++<3)AppendBotLog("reboot: the card hides by its own event\n");
    return true;
}
inline void TickLeavingCards(double Now){
    for(auto& L:LeavingCards){
        auto State=L.State.Get();bool Again=false; // the same player is out again, with a new card
        for(auto& C:RescueCards)Again|=State && C.State.Get()==State && !C.Done && !C.Collected;
        if(L.ListAt>0 && Now>=L.ListAt){L.ListAt=0;if(State && !Again)ShowCardState(State,false,FVector{},0);}
        if(L.GoneAt>0 && Now>=L.GoneAt){
            if(auto Chip=L.Chip.Get();Chip && !Chip->bActorIsBeingDestroyed)Chip->K2_DestroyActor();
            L.GoneAt=0;
            if(!Again)std::erase_if(LentConnections,[&](auto& C){auto S=C.State.Get();return !S || S==State;});
        }
    }
    std::erase_if(LeavingCards,[&](auto& L){return (L.ListAt<=0 && L.GoneAt<=0) || L.GoneAt>Now+60;});
}
inline void RemoveRescueChip(RescueCard& Card){
    if(Card.Rival)return;
    auto State=Card.State.Get();const double Now=UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    if(auto Chip=Card.Chip.Get();Chip && !Chip->bActorIsBeingDestroyed && State && HideCard(Chip)){
        // The squad list hears "collected" (SyncCarriedCards) before "no card on the ground", or it draws the red cross.
        LeavingCards.push_back({Card.Chip,TWeakObjectPtr<AFortPlayerStateAthena>(State),Now+.3,Now+3});
        Card.Chip={};return;
    }
    if(auto Chip=Card.Chip.Get();Chip&&!Chip->bActorIsBeingDestroyed)Chip->K2_DestroyActor();
    Card.Chip={};
    for(auto& L:LeavingCards)if(State && L.State.Get()==State)return; // already leaving
    // A card the game dropped by itself for the same player goes too.
    if(State)if(auto Type=RescueChipClass()){
        TArray<AActor*> Chips{};UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(),Type,&Chips);
        for(auto Chip:Chips)if(Chip && !Chip->bActorIsBeingDestroyed){auto Off=Chip->GetOffset("OwnerPlayerState");
            if(Off!=uint32(-1) && GetFromOffset<AFortPlayerStateAthena*>(Chip,Off)==State)Chip->K2_DestroyActor();}
        Chips.Free();
    }
    ReturnConnection(Card);
    ShowCardState(State,false,FVector{},0);
}
inline void TickApolloHumanRescue(RescueCard& Card,UNetDriver* Net,double Now){
    if(!Net)return;
    auto Lying=Card.Chip.Get();if(Lying && Lying->bActorIsBeingDestroyed)Lying=nullptr;
    // Before ShowAt the card may still hide by its own start-up check (UncoverCard brings it back).
    if(!Card.Collected && ApolloMatch::TakenByGame(Card.HadChip,Lying!=nullptr,Now,Card.Expires,Lying && Card.ShowAt<=0 && CardBit(Lying,"HideAndKill")==1)){
        Card.Collected=true;Card.NextScan=0;
        LeavingCards.push_back({Card.Chip,Card.State,Now+.3,Now+3});Card.Chip={}; // the squad list hears "collected" first
        AppendBotLog("reboot: card collected through the game's own pickup\n");
    }
    if(!Card.Collected && !Card.Chip.Get()){
        FindRescueActor(Card,Card.Drop,Now);
        if(!Card.Chip.Get() && !Card.SpawnAttempted){
            Card.SpawnAttempted=true;
            Card.Chip=SpawnApolloCard(Card);
        }
        if(Card.Chip.Get()){Card.ShowAt=Now+2.5;Card.HadChip=true;ShowCardState(Card.State.Get(),true,Card.Drop,Card.Expires);}
    }
    if(!Card.Collected && Card.ShowAt>0 && Now>=Card.ShowAt){Card.ShowAt=0;if(auto Chip=Card.Chip.Get();Chip && !Chip->bActorIsBeingDestroyed)UncoverCard(Chip);}
    auto CurrentRunner=Card.HumanRunner.Get();
    for(auto Connection:Net->ClientConnections){
        auto PC=Connection?Connection->PlayerController:nullptr;
        if(PC==Card.Player.Get() || !CanCarryHumanCard(PC,Card.Team))continue;
        auto Pawn=PC->MyFortPawn;
        const auto Position=Pawn->K2_GetActorLocation();
        if(!Card.Collected && FlatDistance(Position,Card.Drop)<=170 && fabs(Position.Z-Card.Drop.Z)<=150){
            Card.Collected=true;
            Card.NextScan=0;
            RemoveRescueChip(Card);
            AppendBotLog("reboot: card collected by a human teammate\n");
            return;
        }
        if(!Card.Collected || (CurrentRunner && CurrentRunner!=PC))continue;
        FindVanBeside(Card,Position,Now);
        if(auto Started=Card.Beside.Get();Started && ApolloMatch::GameStartedVan(VanState(Started),!CurrentRunner || CurrentRunner==PC,Card.VanWasFree)){
            Card.Van=Started;
            if(Card.VanStarted<=0){Card.VanStarted=Now;char L[80];snprintf(L,sizeof(L),"reboot: the game started the van, state %d\n",VanState(Started));AppendBotLog(L);}
            if(Now-Card.VanStarted<3)return;
            Card.VanWasFree=false;Card.VanStarted=0;
            if(UseVan(Card,Started->K2_GetActorLocation()+FVector{0,0,120},Now))AppendBotLog("reboot: human teammate completed the van reboot\n");
            return;
        }
        if(!CurrentRunner || !AvailableVan(Card.Van.Get(),Now))FindRescueActor(Card,Position,Now);
        if(auto Near=Card.Beside.Get();Near && AvailableVan(Near,Now))Card.Van=Near;
        auto Van=Card.Van.Get();
        if(!AvailableVan(Van,Now))continue;
        const auto Location=Van->K2_GetActorLocation();
        if(FlatDistance(Position,Location)>350 || fabs(Position.Z-Location.Z)>200)continue;
        const float Vitals=Pawn->GetHealth()+Pawn->GetShield();
        if(!CurrentRunner || Vitals<Card.RunnerVitals || Now<Card.HumanUseStarted){
            Card.HumanRunner=PC;
            Card.HumanUseStarted=Now;
            Card.RunnerVitals=Vitals;
            return;
        }
        if(Now-Card.HumanUseStarted>=10 && UseVan(Card,Location+FVector{0,0,120},Now)){
            AppendBotLog("reboot: human teammate completed the van reboot\n");
        }
        return;
    }
    Card.HumanRunner={};
}
inline void TickReturned(){
    const auto Now=GetTickCount64();
    for(auto& R:ReturnedPlayers){
        auto PC=R.PC.Get();if(!PC || PC->bActorIsBeingDestroyed || !PC->MyFortPawn || PC->MyFortPawn->GetHealth()<=0){R.At=0;continue;}
        if(Now<R.At)continue;R.At=0;
        auto Fn=PC->GetFunction("ClientRestart");if(!Fn)continue;
        PC->Call<void>(Fn,PC->MyFortPawn);AppendBotLog("reboot: controls handed back to the player\n");
    }
    ReturnedPlayers.erase(std::remove_if(ReturnedPlayers.begin(),ReturnedPlayers.end(),[](auto& R){return !R.At;}),ReturnedPlayers.end());
}
inline FUniqueNetIdRepl* NeodymiumNetId(AFortPlayerStateAthena* PS);
// The game lists the collected cards on the controller's resurrection component; the squad list reads it there. Only bots' cards,
// and only entries added here are taken out again.
inline std::vector<void*> CarriedIds;
inline void SyncCarriedCards(UNetDriver* Net){
    if(!Net || (RescueCards.empty() && CarriedIds.empty()) || !NeodymiumNetIdKnown())return;
    const auto Size=FUniqueNetIdRepl::Size();bool Held=false;
    for(auto Connection:Net->ClientConnections){
        auto PC=Connection?Connection->PlayerController:nullptr;if(!PC || PC->bActorIsBeingDestroyed)continue;
        auto Mine=(AFortPlayerStateAthena*)PC->PlayerState;if(!Mine)continue;
        auto Off=PC->GetOffset("ResurrectionComponent");auto Part=Off==uint32(-1)?nullptr:GetFromOffset<UObject*>(PC,Off);if(!Part)continue;
        auto List=Part->GetOffset("PlayerIdsForResurrection");if(List==uint32(-1))continue;
        auto& Ids=GetFromOffset<TArray<uint8>>(Part,List);bool Changed=false;
        std::vector<void*> Want;
        for(auto& C:RescueCards){
            auto State=C.State.Get();if(!C.OfBot || C.Team!=Mine->TeamIndex || !State || State->bActorIsBeingDestroyed)continue;
            if(!ApolloMatch::CarriesCard(C.Collected,C.Done))continue;
            auto Id=NeodymiumNetId(State);auto Key=Id?GetFromOffset<void*>(Id,8):nullptr;auto Shared=Id?GetFromOffset<uint8*>(Id,16):nullptr;if(!Key || !Shared)continue;
            Want.push_back(Key);bool Has=false;
            for(int I=0;I<Ids.Num();++I)Has|=GetFromOffset<void*>(&Ids.Get(I,Size),8)==Key;
            if(Has)continue;
            std::vector<uint8> New(size_t(Size),0);memcpy(New.data(),Id,24); // vtable and shared ID; the cached bytes stay the player state's own
            InterlockedIncrement((volatile LONG*)(Shared+8));Ids.Add(*New.data(),Size);Changed=true;
            if(std::find(CarriedIds.begin(),CarriedIds.end(),Key)==CarriedIds.end())CarriedIds.push_back(Key);
            static int Told=0;if(Told++<8)AppendBotLog("reboot: the collected card shows in the squad list\n");
        }
        for(int I=Ids.Num()-1;I>=0;--I){
            auto Key=GetFromOffset<void*>(&Ids.Get(I,Size),8);
            if(std::find(CarriedIds.begin(),CarriedIds.end(),Key)==CarriedIds.end())continue;
            if(std::find(Want.begin(),Want.end(),Key)!=Want.end()){Held=true;continue;}
            InterlockedDecrement((volatile LONG*)(GetFromOffset<uint8*>(&Ids.Get(I,Size),16)+8)); // our own reference; a bot's ID is never freed
            Ids.Remove(I,Size);Changed=true;
        }
        if(Changed)PC->ForceNetUpdate();
    }
    if(!Held)CarriedIds.clear();
}
// A final place tells the game a player is out for good: it draws the red cross instead of the collected card. While a bot's card
// is still in play the place waits here; it comes back when the card is lost.
inline void HoldPlace(RescueCard& C,AFortPlayerStateAthena* State,bool Hold){
    if(!C.OfBot || !State || State->bActorIsBeingDestroyed || !State->HasPlace())return;
    if(Hold?State->Place<=0:(C.Place<=0 || State->Place>0))return;
    if(Hold)C.Place=State->Place;
    State->Place=Hold?0:C.Place;State->OnRep_Place();State->ForceNetUpdate();
}
// The squad's players see the nearest free van marked while the card is in hand. One mark, however many cards they carry.
inline void ClearVanMark(RescueCard& C){
    for(auto& [Ref,Mark]:C.VanMarks)if(auto PC=Ref.Get();PC && ConnectedSquadPlayer(PC))NeodymiumMapMarks::Forget(PC,Mark,nullptr);
    C.VanMarks.clear();C.MarkedVan={};
}
inline void MarkNearestVan(RescueCard& C,UNetDriver* Net,double Now){
    if(!C.Collected || C.Rival || !Net || Now<C.NextVanMark)return;
    C.NextVanMark=Now+3;
    for(auto& Other:RescueCards)if(&Other!=&C && !Other.Done && !Other.VanMarks.empty() && Other.Team==C.Team)return;
    auto Carrier=C.HumanRunner.Get()?C.HumanRunner.Get()->MyFortPawn:C.Runner.Get();
    if(!Carrier || Carrier->bActorIsBeingDestroyed)for(auto Connection:Net->ClientConnections)
        if(auto PC=Connection?Connection->PlayerController:nullptr;PC && CanCarryHumanCard(PC,C.Team)){Carrier=PC->MyFortPawn;break;}
    const auto From=Carrier && !Carrier->bActorIsBeingDestroyed?Carrier->K2_GetActorLocation():C.Drop;
    AActor* Near=nullptr;double Best=1.e12;
    for(auto& Ref:IslandVans())if(auto Van=Ref.Get();AvailableVan(Van,Now))
        if(const double Score=ApolloMatch::MarkScore(FlatDistance(From,Van->K2_GetActorLocation()),Van==C.MarkedVan.Get());Score<Best){Best=Score;Near=Van;}
    if(Near==C.MarkedVan.Get())return;
    ClearVanMark(C);if(!Near)return;
    C.MarkedVan=Near;
    for(auto Connection:Net->ClientConnections){
        auto PC=Connection?Connection->PlayerController:nullptr;auto PS=PC?(AFortPlayerStateAthena*)PC->PlayerState:nullptr;
        if(!PS || PS->TeamIndex!=C.Team)continue;
        if(const auto Mark=NeodymiumMapMarks::Put(PC,Near);Mark.Instance!=-1)C.VanMarks.emplace_back(PC,Mark);
    }
    char L[96];snprintf(L,sizeof(L),"reboot: nearest van marked for %d player(s), %.0f away\n",int(C.VanMarks.size()),Best);AppendBotLog(L);
}
inline void TickRescueCards(UWorld* World,AFortGameStateAthena* GS){
    TickReturned();
    // How the van goes on after a reboot (the game's own cooldown).
    for(auto& V:UsedVans){static std::unordered_map<AActor*,int> Seen;auto Van=V.Actor.Get();const int State=VanState(Van);
        if(auto& Old=Seen.try_emplace(Van,-2).first->second;Old!=State){Old=State;char L[64];snprintf(L,sizeof(L),"reboot: the used van is in state %d\n",State);AppendBotLog(L);}}
    if(World){SyncCarriedCards((UNetDriver*)World->NetDriver);TickLeavingCards(UGameplayStatics::GetTimeSeconds(World));}
    if(RescueCards.empty()||!World||!GS)return;
    auto Net=(UNetDriver*)World->NetDriver;
    double Now=UGameplayStatics::GetTimeSeconds(World);
    auto Phases=FindEnum("EAthenaGamePhase");
    auto End=Phases?Phases->GetValue("EndGame"):-1;
    const bool Ended=End>=0 && GS->HasGamePhase() && GS->GamePhase>=End;
    for(auto& C:RescueCards){
        if(C.Done)continue;
        auto PC=C.Player.Get();auto PS=C.State.Get();
        auto Lost=C.OfBot?LostBot(C):nullptr;
        if(!PS||PS->TeamIndex!=C.Team||(C.OfBot?!Lost||!Lost->Eliminated:!ConnectedSquadPlayer(PC)||PC->PlayerState!=PS)){C.Done=true;continue;}
        auto Pawn=C.OfBot?nullptr:PC->MyFortPawn;
        if(Pawn && Pawn!=C.LostPawn.Get() && !Pawn->bActorIsBeingDestroyed && Pawn->GetHealth()>0 && PC->Pawn==Pawn){
            C.Done=true;continue;
        }
        bool Alive=false;
        Alive=SquadLeft(PS,C.Team);
        if(Ended || !Alive || (!C.Collected && Now>=C.Expires)){
            C.Done=true;
            if(!C.OfBot)SendHumanMatchResults(PC,Ended && GS->WinningTeam==C.Team?1:C.Place,C.Place);
            if(!C.Rival)AppendBotLog("reboot: card expired or team finished\n");
        }else if(!C.Rival){HoldPlace(C,PS,true);TickApolloHumanRescue(C,Net,Now);MarkNearestVan(C,Net,Now);}
    }
    for(auto& Card:RescueCards)if(Card.Done){
        if(auto Lost=Card.OfBot && !Card.Rival?LostBot(Card):nullptr;Lost && Lost->Eliminated)HoldPlace(Card,Card.State.Get(),false);
        RemoveRescueChip(Card);ClearVanMark(Card);
    }
    RescueCards.erase(std::remove_if(RescueCards.begin(),RescueCards.end(),[](auto& C){return C.Done;}),RescueCards.end());
    UsedVans.erase(std::remove_if(UsedVans.begin(),UsedVans.end(),[&](auto& V){return !V.Actor.Get()||V.Until<=Now;}),UsedVans.end());
}
// A runner that has to swim on the way stays the runner.
inline void KeepRescueClaim(Bot& B){
    if(RescueCards.empty())return;
    const double Now=UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    for(auto& C:RescueCards)if(!C.Done && C.Runner.Get()==B.Pawn){
        C.ClaimUntil=Now+1.5;C.LastAdvance=Now;
        const double D=FlatDistance(B.Pawn->K2_GetActorLocation(),C.Collected && C.Van.Get()?C.Van.Get()->K2_GetActorLocation():C.Drop);
        if(D<C.Best-60){C.Best=D;C.LastGain=Now;}
        else if(B.SwimTime<40)C.LastGain=(std::max)(C.LastGain,Now-5.); // swimming around something is not standing still
    }
}
// Where a teammate on the way to the card or the van is going.
inline bool RescueGoal(Bot& B,FVector& Goal){
    if(RescueCards.empty())return false;
    const double Now=UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    for(auto& C:RescueCards)if(!C.Done && C.Runner.Get()==B.Pawn && Now<=C.ClaimUntil){
        if(C.Collected && !C.Van.Get())continue;
        Goal=C.Collected?C.Van.Get()->K2_GetActorLocation():C.Drop;return true;
    }
    return false;
}
// The runner swims and the card lies in the water: where it is. Takes the card when there.
inline bool FloatingCard(Bot& B,const FVector& P,float DT,FVector& At){
    if(RescueCards.empty())return false;
    const double Now=UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    for(auto& C:RescueCards)if(!C.Done && !C.Collected && C.Runner.Get()==B.Pawn && Now<=C.ClaimUntil){
        const double D=FlatDistance(P,C.Drop);
        if(D>6000 || fabs(P.Z-C.Drop.Z)>400)return false;
        auto Top=C.Drop,Bottom=C.Drop;Top.Z=P.Z+60;Bottom.Z=P.Z-500;bool Hit=false;FVector Ground{},Normal{};
        if(ProbeGround(B.Pawn,Top,Bottom,12,Hit,Ground,Normal) && Hit && BotSwimming::IsShore(Ground.Z-P.Z))return false; // it lies on land
        At=C.Drop;
        if(D<=220){
            if(Now-C.LastUse>.65)C.Progress=0;
            C.LastUse=Now;C.Progress+=std::clamp(DT,0.f,.35f);
            if(C.Progress>=.5){
                C.Collected=true;C.Progress=0;C.NextScan=0;C.Best=1.e12;C.LastAdvance=C.LastGain=Now;
                RemoveRescueChip(C);AppendBotLog("reboot: teammate picked up card from the water\n");
            }
        }
        return true;
    }
    return false;
}
inline bool UpdateHumanReboot(Bot& B,float DT,bool InStorm=false){
    if(RescueCards.empty()||!B.State||B.Pawn->IsDBNO())return false;
    const double Now=UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    for(auto& C:RescueCards){
        if(C.Done||C.HumanRunner.Get()||B.State->TeamIndex!=C.Team||!StandingRunner(B,C.Team))continue;
        auto Runner=C.Runner.Get();
        if(!Runner||Runner->bActorIsBeingDestroyed||Runner->IsDBNO()||Runner->GetHealth()<=0||Now>C.ClaimUntil){
            Runner=nullptr;double Best=1.e12;
            for(auto& M:Bots)if(StandingRunner(M,C.Team)&&!M.ReviveTarget.Get()&&!M.GuardMode){
                const auto At=M.PawnRef.Get()->K2_GetActorLocation();
                auto Carry=C.Collected?C.Van.Get():nullptr;
                auto D=FlatDistance(At,Carry && !Carry->bActorIsBeingDestroyed?Carry->K2_GetActorLocation():C.Drop);
                // One caught by the storm gets out first, so another teammate goes.
                double Out,Next;OutsideCircles(At,Out,Next);
                if(Out>0)D+=1.e9;
                if(Now<C.HeldUntil && M.PawnRef.Get()==C.Held.Get())D+=1.e10;
                if(D<Best){Best=D;Runner=M.PawnRef.Get();}
            }
            C.Runner=Runner;C.ClaimUntil=Now+1.5;C.Progress=0;C.Best=1.e12;C.LastAdvance=C.LastGain=Now;
        }
        if(Runner!=B.Pawn)continue;
        C.ClaimUntil=Now+1.5;
        if(C.Rival && FightBeforeRescue(B)){C.LastGain=C.LastAdvance=Now;return false;}
        auto P=B.Pawn->K2_GetActorLocation();
        if(C.Collected && !AvailableVan(C.Van.Get(),Now)){C.Van={};C.Progress=0;}
        if(C.Collected?!C.Van.Get():!C.Rival && !C.Chip.Get())FindRescueActor(C,P,Now);
        if(C.Collected && !C.Van.Get() && Now-C.LastAdvance>=2.f){
            C.ClaimUntil=0;
            C.LastAdvance=Now;
        }
        auto Van=C.Van.Get();
        if(C.Collected&&!Van)continue;
        auto Goal=C.Collected?Van->K2_GetActorLocation():C.Drop;
        const double D=FlatDistance(P,Goal);
        double GoalNow,GoalNext;OutsideCircles(Goal,GoalNow,GoalNext);
        if(InStorm || ApolloMatch::GoalInStorm(GoalNow)){
            if(C.Collected && GoalNow>0 && Now>=C.NextScan){C.Van={};FindRescueActor(C,P,Now);} // the storm took this van: look for another
            continue;
        }
        StopBotFire(B);B.Regrouping=false;B.DecisionMove=false;
        if(B.Harvesting)FinishHarvest(B);
        if(!ApolloMatch::InReach(D,P.Z-Goal.Z,C.Collected)){
            C.Progress=0;B.Target=Goal;B.Pursuing=true;B.DirectionTime=2;
            if(D<C.Best-60){C.Best=D;C.LastAdvance=C.LastGain=Now;if(D<C.VanNear-1500){C.VanNear=D;C.VanFails=0;}}
            if(B.Route || !B.Way.empty())C.LastGain=(std::max)(C.LastGain,Now-6.); // on the way round something: give it time
            if(ApolloMatch::PassCardOn(Now-C.LastGain)){
                C.Held=B.Pawn;C.HeldUntil=Now+25.;C.ClaimUntil=0;C.LastGain=Now;
                if(C.Collected && ApolloMatch::GiveUpVan(++C.VanFails)){C.Avoid=C.Van;C.AvoidUntil=Now+60.;C.Van={};C.VanFails=0;C.VanNear=1.e12;C.NextScan=0;AppendBotLog("reboot: nobody gets to this van, looking for another\n");}
                static int Told=0;if(Told++<30){char L[140];snprintf(L,sizeof(L),"reboot: the runner got nowhere, %.0f from the %s, another teammate goes\n",D,C.Collected?"van":"card");AppendBotLog(L);}
            }
            if(Now-C.LastAdvance>5){TryLedgeDescent(B,P,Goal);C.LastAdvance=Now;B.ProbeTime=0;}
            SetBotReason(B,C.Collected?"heading to reboot van":"retrieving reboot card");
            B.RescueErrand=true;UpdateBotNavigation(B,DT,true,true);B.RescueErrand=false;return true;
        }
        if(B.Driver)B.Driver->StopMovement();
        if(auto M=(RoamingMovement*)B.Pawn->CharacterMovement)M->StopMovementImmediately();
        if(Now-C.LastUse>.65)C.Progress=0;
        C.LastUse=Now;C.Progress+=std::clamp(DT,0.f,.35f);
        if(!C.Collected){
            if(C.Progress<.5)return true;
            C.Collected=true;C.Progress=0;C.NextScan=0;C.Best=1.e12;C.LastAdvance=C.LastGain=Now;
            RemoveRescueChip(C);
            AppendBotLog(C.Rival?"reboot: an opposing squad picked up its card\n":"reboot: teammate picked up card\n");return true;
        }
        SetBotReason(B,"using reboot van");
        if(C.Progress<10)return true;
        if(!AvailableVan(Van,Now)||C.State.Get()==nullptr)return true;
        C.Progress=0;
        auto Spawn=P;Spawn.Z+=120;
        auto Off=Van->GetOffset("ResurrectLocation");
        if(Off!=uint32(-1)){
            auto Point=GetFromOffset<AActor*>(Van,Off);
            if(Point&&!Point->bActorIsBeingDestroyed)Spawn=Point->K2_GetActorLocation();
        }
        if(UseVan(C,Spawn,Now)){
            AppendBotLog(C.OfBot?"reboot: teammate returned to play\n":C.Player.Get() && C.Player.Get()->GetFunction("ClientClearDeathNotification")?"reboot: teammate returned to play, death screen taken down\n":"reboot: teammate returned to play, this build cannot take the death screen down\n");
        }else AppendBotLog("reboot: respawn failed, retaining card\n");
        return true;
    }
    return false;
}

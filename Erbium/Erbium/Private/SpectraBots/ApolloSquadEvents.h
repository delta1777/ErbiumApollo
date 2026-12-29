#pragma once
// Included inside SpectraBots after the roster helpers: what a Chapter 2 squad sees of its members (bars, knocked item)
// and the 14.60 encounters (recruited Stark robots, bot reboot, Iron Man's suit). The rules are in ApolloMatchPolicy.h.
inline void UpdateBotNavigation(Bot&,float,bool,bool);

// ---- Squad list bars: health and shield of bot teammates -------------------------------------------------------
inline void SyncApolloTeamData(AActor* Private,uint8 Team){
    static ApolloMatch::TeamLayout Layout;static uint32 RepOff=0,ItemsOff=0;static int State=0; // 0 new, 1 ready, 2 unusable
    if(!Private || Private->bActorIsBeingDestroyed || State==2)return;
    if(!State){
        State=2;
        auto Rep=FindStruct("PrivateTeamDataArray");auto Item=FindStruct("PrivateTeamDataItem");
        RepOff=Private->GetOffset("RepData");
        if(!Rep || !Item || RepOff==uint32(-1)){AppendBotLog("squad bars: team data not found\n");return;}
        ItemsOff=Rep->GetOffset("Items");
        Layout={int(Item->GetPropertiesSize()),int(Item->GetOffset("Value")),int(Item->GetOffset("PlayerId")),0};
        if(Layout.Id<0)Layout.Id=int(Item->GetOffset("PlayerID"));
        Layout.Kind=Layout.Id+FUniqueNetIdRepl::Size();
        char L[160];snprintf(L,sizeof(L),"squad bars: team data entry size=%d value=%d id=%d kind=%d items=%d\n",Layout.Size,Layout.Value,Layout.Id,Layout.Kind,int(ItemsOff));AppendBotLog(L);
        if(ItemsOff==uint32(-1) || !ApolloMatch::KnownLayout(Layout)){AppendBotLog("squad bars: unexpected team data layout, left alone\n");return;}
        State=1;
    }
    auto Rep=(SDK::FFastArraySerializer*)((uint8*)Private+RepOff);
    auto& Items=GetFromOffset<TArray<uint8>>(Private,RepOff+ItemsOff);
    static int KnownRun=0; // from a player's team; a team of bots has no entries of its own to copy the pattern from
    if(Items.Num()>512 || (Items.Num()<=0 && !KnownRun))return; // the game writes the player's own run first
    const int Run=Items.Num()?ApolloMatch::TeamTemplate(&Items.Get(0,Layout.Size),Items.Num(),Layout):KnownRun;
    if(Run)KnownRun=Run;
    if(!Run){
        static int Told=0;if(Told++<3){
            char L[80];snprintf(L,sizeof(L),"squad bars: %d entries without a known pattern\n",Items.Num());AppendBotLog(L);
            for(int I=0;I<Items.Num() && I<8;++I){auto Item=&Items.Get(I,Layout.Size);std::string Hex="squad bars: raw";for(int K=0;K<Layout.Size && K<80;++K){char H[4];snprintf(H,sizeof(H)," %02x",Item[K]);Hex+=H;}AppendBotLog((Hex+"\n").c_str());}
        }
        return;
    }
    // The game writes the player's own entries: how they look standing and knocked (a few log lines a match).
    if(auto Net=(UNetDriver*)UWorld::GetWorld()->NetDriver)for(auto C:Net->ClientConnections){
        auto PC=C?(AFortPlayerControllerAthena*)C->PlayerController:nullptr;auto PS=PC?(AFortPlayerStateAthena*)PC->PlayerState:nullptr;
        auto Body=PC?PC->MyFortPawn:nullptr;if(!PS || PS->TeamIndex!=Team || !Body || Body->bActorIsBeingDestroyed)continue;
        auto Id=NeodymiumNetId(PS);void* Key=Id?GetFromOffset<void*>(Id,8):nullptr;if(!Key || !Items.Num())continue;
        const int At=ApolloMatch::FindTeamRun(&Items.Get(0,Layout.Size),Items.Num(),Key,Layout);if(At<0)continue;
        static int Last=-1,Told=0;static ULONGLONG Since=0;const int Down=Body->IsDBNO();
        if(Down!=Last){Last=Down;Since=GetTickCount64();}
        if(Since && GetTickCount64()-Since>1500 && Told++<12){Since=0;std::string Line=Down?"squad bars: own entries knocked":"squad bars: own entries standing";
            for(int K=0;K<Run;++K){char V[40];snprintf(V,sizeof(V)," %d=%.1f",K,GetFromOffset<float>(&Items.Get(At+K,Layout.Size),Layout.Value));Line+=V;}
            AppendBotLog((Line+"\n").c_str());}
    }
    int Added=0,Updated=0;
    for(auto& B:Bots){
        auto PS=B.State;if(B.StarkGuard || !PS || PS->bActorIsBeingDestroyed || PS->TeamIndex!=Team)continue;
        auto Id=NeodymiumNetId(PS);void* Key=Id?GetFromOffset<void*>(Id,8):nullptr;if(!Key || !GetFromOffset<void*>(Id,16))continue;
        // An eliminated bot's body is gone soon after: only the checked reference may be read.
        auto Body=B.Eliminated?nullptr:B.PawnRef.Get();if(Body && Body->bActorIsBeingDestroyed)Body=nullptr;
        // No body yet (bus, replaced pawn): still alive and unhurt.
        const float Health=Body?Body->GetHealth():100.f,Shield=Body?Body->GetShield():0.f;
        int At=Items.Num()?ApolloMatch::FindTeamRun(&Items.Get(0,Layout.Size),Items.Num(),Key,Layout):-1;
        if(At<0){
            At=Items.Num();
            for(int K=0;K<Run;++K){
                std::vector<uint8> New(size_t(Layout.Size),0);
                auto Head=(SDK::FFastArraySerializerItem*)New.data();Head->ReplicationID=-1;Head->ReplicationKey=-1;Head->MostRecentArrayReplicationKey=-1;
                memcpy(New.data()+Layout.Id,Id,K?8:24); // vtable; the first entry also carries the shared ID
                if(!K)InterlockedIncrement((volatile LONG*)(GetFromOffset<uint8*>(Id,16)+8));
                New[Layout.Kind]=uint8(K);
                GetFromOffset<float>(New.data(),Layout.Value)=ApolloMatch::TeamValue(K,!B.Eliminated,Health,Shield);
                Items.Add(*New.data(),Layout.Size);
            }
            for(int K=0;K<Run;++K)Rep->MarkItemDirty(*(SDK::FFastArraySerializerItem*)&Items.Get(At+K,Layout.Size));
            ++Added;continue;
        }
        for(int K=1;K<=4;++K){
            auto Item=&Items.Get(At+K,Layout.Size);const float Want=ApolloMatch::TeamValue(K,!B.Eliminated,Health,Shield);
            if(fabsf(GetFromOffset<float>(Item,Layout.Value)-Want)<.5f)continue;
            GetFromOffset<float>(Item,Layout.Value)=Want;Rep->MarkItemDirty(*(SDK::FFastArraySerializerItem*)Item);++Updated;
        }
    }
    if(Added || Updated)Private->ForceNetUpdate();
    static int Told=0;if((Added || Updated) && Told++<40){char L[160];snprintf(L,sizeof(L),"squad bars: team %d, %d entries per player, %d bots added, %d values changed, %d entries\n",int(Team),Run,Added,Updated,Items.Num());AppendBotLog(L);}
}
inline void SyncApolloTeamDataSafe(AActor*,uint8);
// The game makes team actors only for teams with a real player. A squad of bots gets one, of the same classes, once a
// player watches it. It is not added to the game state's team list, so the match rules do not see it.
inline AActor* MakeWatchedTeam(AFortPlayerStateAthena* Own,uint8 Index){
    auto Like=ReadRef(Own,"PlayerTeam"),LikePrivate=ReadRef(Own,"PlayerTeamPrivate");
    if(!Like || !LikePrivate || Like->bActorIsBeingDestroyed || LikePrivate->bActorIsBeingDestroyed)return nullptr;
    const auto IndexAt=Like->GetOffset("Team");
    if(IndexAt==uint32(-1) || RefKind(Like,"PrivateInfo")==ObjectRefKind::Unknown || RefKind(LikePrivate,"TeamInfo")==ObjectRefKind::Unknown)return nullptr;
    static std::unordered_map<int,int> Tries;static UWorld* World=nullptr;
    if(World!=UWorld::GetWorld()){World=UWorld::GetWorld();Tries.clear();}
    if(Tries[Index]++)return nullptr;
    auto Team=UWorld::SpawnActor<AActor>(Like->Class,FVector{});auto Private=UWorld::SpawnActor<AActor>(LikePrivate->Class,FVector{});
    if(!Team || !Private){if(Team)Team->K2_DestroyActor();if(Private)Private->K2_DestroyActor();AppendBotLog("watched squad: team actor failed to spawn\n");return nullptr;}
    GetFromOffset<uint8>(Team,IndexAt)=Index;WriteRef(Team,"PrivateInfo",Private);WriteRef(Private,"TeamInfo",Team);
    for(auto Actor:{Team,Private}){Actor->bReplicates=true;Actor->bOnlyRelevantToOwner=false;Actor->bNetUseOwnerRelevancy=false;Actor->bAlwaysRelevant=Actor==Team;}
    int Members=0;
    for(auto& B:Bots)if(B.State && !B.State->bActorIsBeingDestroyed && B.State->TeamIndex==Index && !B.StarkGuard){
        WriteRef(B.State,"PlayerTeam",Team);WriteRef(B.State,"PlayerTeamPrivate",Private);B.State->ForceNetUpdate();++Members;}
    Team->ForceNetUpdate();Private->ForceNetUpdate();
    char L[120];snprintf(L,sizeof(L),"watched squad: made a team actor for team %d (%d members)\n",int(Index),Members);AppendBotLog(L);
    return Team;
}
// An eliminated player who watches another squad sees that squad's list: it needs the same data as their own.
inline void SyncWatchedTeam(AFortPlayerControllerAthena* PC,AFortPlayerStateAthena* Own){
    auto View=PC?PC->GetViewTarget():nullptr;if(!View || View->bActorIsBeingDestroyed)return;
    for(auto& B:Bots){
        if(B.PawnRef.Get()!=View || !B.State || B.State->bActorIsBeingDestroyed || B.State->TeamIndex==Own->TeamIndex)continue;
        auto Team=ReadRef(B.State,"PlayerTeam"),Private=ReadRef(B.State,"PlayerTeamPrivate");
        if(!Private && Team)Private=ReadRef(Team,"PrivateInfo");
        if(!Team){Team=MakeWatchedTeam(Own,uint8(B.State->TeamIndex));if(Team)Private=ReadRef(B.State,"PlayerTeamPrivate");}
        static int Told=0,Last=-1;if(Last!=int(B.State->TeamIndex) && Told++<30){Last=B.State->TeamIndex;auto Id=NeodymiumNetId(B.State);
            char L[160];snprintf(L,sizeof(L),"watched squad: team %d, team actor=%d private=%d id=%d\n",Last,Team!=nullptr,Private!=nullptr,Id && GetFromOffset<void*>(Id,8));AppendBotLog(L);}
        if(Private)SyncApolloTeamDataSafe(Private,uint8(B.State->TeamIndex));
        return;
    }
}
inline void SyncApolloTeamDataSafe(AActor* Private,uint8 Team){
    static bool Off=false;if(Off)return;
    __try{SyncApolloTeamData(Private,Team);}__except(EXCEPTION_EXECUTE_HANDLER){Off=true;AppendBotLog("squad bars: exception, switched off for this match\n");}
}
// The colour of a squad member is chosen by the player's game. What the server knows about the squad, in roster order,
// to compare with the colours on screen.
inline void LogSquadIdentity(AFortGameStateAthena* GS,AFortPlayerStateAthena* Own){
    static std::string Last;static int Lines=0;
    if(!GS || !Own || Lines>=30 || !GS->HasGameMemberInfoArray() || !NeodymiumNetIdKnown())return;
    std::string Text;int Row=0;
    auto Number=[](AFortPlayerStateAthena* PS,const char* Name,int Bytes)->int{auto O=PS->GetOffset(Name);return O==uint32(-1)?-1:Bytes==2?int(GetFromOffset<int16>(PS,O)):GetFromOffset<int32>(PS,O);};
    for(int I=0;I<GS->GameMemberInfoArray.Members.Num();++I){
        auto& M=GS->GameMemberInfoArray.Members.Get(I,FGameMemberInfo::Size());if(M.TeamIndex!=Own->TeamIndex)continue;
        auto Key=GetFromOffset<void*>(&M.MemberUniqueId,8);AFortPlayerStateAthena* PS=nullptr;
        if(NeodymiumNetId(Own) && GetFromOffset<void*>(NeodymiumNetId(Own),8)==Key)PS=Own;
        for(auto& B:Bots)if(!PS && B.State && !B.State->bActorIsBeingDestroyed && NeodymiumNetId(B.State) && GetFromOffset<void*>(NeodymiumNetId(B.State),8)==Key)PS=B.State;
        char L[96];snprintf(L,sizeof(L)," %d:%s member=%d player=%d world=%d",Row++,PS==Own?"self":PS?"bot":"other",I,PS?Number(PS,"PlayerId",4):-1,PS?Number(PS,"WorldPlayerId",2):-1);Text+=L;
    }
    if(Text==Last)return;Last=Text;++Lines;AppendBotLog(("squad order:"+Text+"\n").c_str());
}

// Teammates join the player's squad list one by one, after the player's game has loaded (ApolloSquad::ShowTeammateAt).
inline void HoldTeammates(UWorld* World,UNetDriver* Net){
    if(!World || !Net || !ChapterSquads() || VersionInfo.FortniteVersion<12 || FiftyTeamMode())return;
    struct Seen{UWorld* World=nullptr;long long Connected=0,Ready=0,Last=0;};static std::unordered_map<int,Seen> Teams;
    const auto Now=(long long)GetTickCount64();
    for(auto Conn:Net->ClientConnections){
        auto PC=Conn?(AFortPlayerControllerAthena*)Conn->PlayerController:nullptr;auto PS=PC?(AFortPlayerStateAthena*)PC->PlayerState:nullptr;
        if(!PS || PS->bActorIsBeingDestroyed || PS->TeamIndex<3)continue;
        auto& T=Teams[PS->TeamIndex];if(T.World!=World)T=Seen{World,Now};
        if(!T.Ready && PC->HasAcknowledgedPawn() && PC->AcknowledgedPawn)T.Ready=Now;
        for(auto& B:Bots){
            if(B.RosterShown || !B.State || B.State->TeamIndex!=PS->TeamIndex)continue;
            const auto At=ApolloSquad::ShowTeammateAt(Now,T.Connected,T.Ready,T.Last);
            if(At<0){B.RosterReadyAt=ULONGLONG(Now+60000);continue;}
            B.RosterReadyAt=ULONGLONG(At);B.RosterShown=true;T.Last=At;
            char L[120];snprintf(L,sizeof(L),"squad list: teammate shown in %lld ms, player's game ready for %lld ms\n",At-Now,T.Ready?Now-T.Ready:-1);AppendBotLog(L);
        }
    }
}

// ---- Knocked: the item in the hand ----------------------------------------------------------------------------
inline bool SetItemHidden(AFortPlayerPawnAthena* Pawn,bool Hidden){
    auto Fn=Pawn->GetFunction("SetHolsterWeapon");
    if(Fn){
        const auto& Params=Fn->GetParamsNamed();std::vector<uint8> Data(size_t(Params.Size)+8,0);bool Known=false;
        for(auto& P:Params.NameOffsetMap){
            if(P.Offset+P.ElementSize>Params.Size)continue;
            if(P.Name=="bHolster"){Data[P.Offset]=Hidden;Known=true;}
            else if(P.Name=="bForce")Data[P.Offset]=1;
            else if(P.Name=="HolsterId" && P.ElementSize==sizeof(FName)){static FName Id(L"NeodymiumKnock");memcpy(Data.data()+P.Offset,&Id,sizeof(Id));}
        }
        if(Known)Pawn->ProcessEvent(Fn,Data.data());
    }
    auto Prop=Pawn->GetProperty("bWeaponHolstered");auto Off=Pawn->GetOffset("bWeaponHolstered");
    const bool Now=Prop && Off!=uint32(-1) && (GetFromOffset<uint8>(Pawn,Off)&Prop->GetFieldMask());
    // The weapon actor itself follows, for a weapon that was equipped after the holster.
    if(auto Weapon=(AActor*)Pawn->CurrentWeapon;Weapon && !Weapon->bActorIsBeingDestroyed){
        if(auto Hide=Weapon->GetFunction("SetActorHiddenInGame"))Weapon->Call<void>(Hide,Hidden);
        Weapon->ForceNetUpdate();
    }
    Pawn->ForceNetUpdate();
    return Now;
}
inline void TickKnockedItems(UWorld* World,float DT){
    if(!ChapterSquads() || VersionInfo.FortniteVersion<12 || !World)return;
    static float Wait=0;Wait-=DT;if(Wait>0)return;Wait=.1f;
    struct Held{TWeakObjectPtr<AFortPlayerPawnAthena> Pawn;TWeakObjectPtr<AActor> Weapon;};
    static std::vector<Held> Hidden;static UWorld* Seen=nullptr;if(Seen!=World){Seen=World;Hidden.clear();}
    auto Step=[&](AFortPlayerPawnAthena* Pawn,const char* Who){
        if(!Pawn || Pawn->bActorIsBeingDestroyed)return;
        auto It=std::find_if(Hidden.begin(),Hidden.end(),[&](Held& H){return H.Pawn.Get()==Pawn;});
        const int Do=ApolloMatch::HolsterStep(Pawn->GetHealth()>0,Pawn->IsDBNO(),It!=Hidden.end());
        auto Weapon=(AActor*)Pawn->CurrentWeapon;
        if(!Do){
            if(It!=Hidden.end() && Pawn->IsDBNO() && Weapon && It->Weapon.Get()!=Weapon){It->Weapon=Weapon;SetItemHidden(Pawn,true);}
            return;
        }
        const bool Flag=SetItemHidden(Pawn,Do>0);
        if(Do>0)Hidden.push_back({Pawn,Weapon});
        else{
            if(auto Old=It->Weapon.Get();Old && Old!=Weapon && !Old->bActorIsBeingDestroyed)if(auto Show=Old->GetFunction("SetActorHiddenInGame"))Old->Call<void>(Show,false);
            Hidden.erase(It);
        }
        static int Told=0;if(Told++<40){char L[140];snprintf(L,sizeof(L),"knock item: %s %s, holstered=%d weapon=%s\n",Who,Do>0?"hidden":"shown again",int(Flag),Weapon?Weapon->Class->Name.ToString().c_str():"none");AppendBotLog(L);}
    };
    if(auto Net=(UNetDriver*)World->NetDriver)for(auto C:Net->ClientConnections)if(C && C->PlayerController)Step(C->PlayerController->MyFortPawn,"player");
    for(auto& B:Bots)if(!B.Eliminated)Step(B.PawnRef.Get(),B.StarkGuard?"npc":"bot");
    Hidden.erase(std::remove_if(Hidden.begin(),Hidden.end(),[](Held& H){auto P=H.Pawn.Get();return !P || P->bActorIsBeingDestroyed;}),Hidden.end());
}

// ---- Stark robots on a player's side ---------------------------------------------------------------------------
inline bool RecruitRobot(Bot& R,AFortPlayerControllerAthena* PC,const char* How){
    auto Owner=PC?(AFortPlayerStateAthena*)PC->PlayerState:nullptr;auto Pawn=R.PawnRef.Get();auto Mine=PC?PC->MyFortPawn:nullptr;
    if(!Owner || !Pawn || !Mine || !R.State || R.Eliminated || Pawn->bActorIsBeingDestroyed || Mine->bActorIsBeingDestroyed)return false;
    int Count=0;for(auto& B:Bots)if(!B.Eliminated && B.RobotOwner.Get()==Owner)++Count;
    ApolloMatch::Robot State{R.StarkGuard,R.PostBoss,R.PostTeam==1,Pawn->IsDBNO() && !R.KnockTimeout,R.RobotOwner.Get()!=nullptr};
    if(!ApolloMatch::CanRecruit(State,!Mine->IsDBNO() && Mine->GetHealth()>0,Count,Pawn->GetDistanceTo(Mine)))return false;
    CompleteDownedBotRevive(Pawn,R.State);
    if(Pawn->IsDBNO()){AppendBotLog("stark robot: could not be stood up, not recruited\n");return false;}
    for(auto& B:Bots)if(B.ReviveTarget.Get()==Pawn)ResetBotRevive(B,1.f);
    R.BleedActive=R.LegacyKnockRestored=R.KnockTimeout=false;R.BleedElapsed=0;
    R.KnockKiller={};R.KnockKillerPawn={};R.KnockCauser={};R.DeathKiller={};R.DeathKillerPawn={};R.DeathCauser={};
    if(auto F=Pawn->GetFunction("SetUsesDBNO"))Pawn->Call<void>(F,true);
    NeodymiumDBNO::RestoreControl(Pawn);
    Pawn->SetHealth(100.f);
    StopBotFire(R);R.Enemy={};R.EnemyVisible=false;
    R.RobotOwner=Owner;R.State->TeamIndex=Owner->TeamIndex; // the team marks it as an ally; it never enters the squad list
    if(auto F=R.State->GetFunction("OnRep_TeamIndex"))if(F->GetParamsNamed().Size==0)R.State->ProcessEvent(F,nullptr);
    EquipStockedInventoryGun(R);
    R.State->ForceNetUpdate();Pawn->ForceNetUpdate();
    if(PC->GetFunction("ClientMessage"))PC->ClientMessage(FString(L"Stark Robot joined your team"),FName(),1.f);
    char L[120];snprintf(L,sizeof(L),"stark robot: recruited by a player (%s), team %d\n",How,int(Owner->TeamIndex));AppendBotLog(L);
    return true;
}
inline Bot* RobotOf(AActor* Pawn){for(auto& B:Bots)if(B.StarkGuard && !B.Eliminated && Pawn && B.Pawn==Pawn)return &B;return nullptr;}
// The game's own action on a knocked opponent (shake down) reaches the server as this RPC.
inline void (*InterrogateOriginal)(UObject*,FFrame&)=nullptr;
inline void InterrogateHook(UObject* Context,FFrame& Stack){
    auto Target=Stack.Locals?*(AActor**)Stack.Locals:nullptr;
    if(InterrogateOriginal)InterrogateOriginal(Context,Stack);
    auto Robot=RobotOf(Target);if(!Robot)return;
    AFortPlayerControllerAthena* PC=nullptr;auto World=UWorld::GetWorld();
    for(const UObject* O=Context;O && !PC;O=O->Outer)if(auto Net=World?(UNetDriver*)World->NetDriver:nullptr)
        for(auto C:Net->ClientConnections)if(C && C->PlayerController && ((UObject*)C->PlayerController==O || (UObject*)C->PlayerController->MyFortPawn==O))PC=C->PlayerController;
    RecruitRobot(*Robot,PC,"shake down");
}
inline void TickRobots(UWorld* World,float DT){
    if(VersionInfo.FortniteVersion!=14.60 || !World)return;
    static bool Hooked=false;
    if(!Hooked){
        Hooked=true;const FName Name(L"ServerInterrogateDBNOPlayer");int Found=0;auto Type=FindClass("Function");
        for(int I=0;I<TUObjectArray::Num();++I){auto O=(UObject*)TUObjectArray::GetObjectByIndex(I);
            if(!O || O->Name.ComparisonIndex!=Name.ComparisonIndex || !Type || !O->IsA(Type))continue;
            auto Fn=(UFunction*)O;if(Fn->GetParamsNamed().Size!=sizeof(void*))continue;
            if(!Found++){InterrogateOriginal=(decltype(InterrogateOriginal))Fn->ExecFunction;Fn->ExecFunction=(void*)&InterrogateHook;}
            AppendBotLog(("stark robot: shake down RPC on "+std::string(O->Outer?O->Outer->Name.ToString().c_str():"?")+"\n").c_str());}
        if(!Found)AppendBotLog("stark robot: no shake down RPC in this season\n");
    }
    static float Wait=0;Wait-=DT;if(Wait>0)return;const float Step=.25f;Wait=Step;
    auto Net=(UNetDriver*)World->NetDriver;if(!Net)return;
    // The same interaction without the game's prompt: crouch beside the knocked robot for three seconds.
    struct Hold{Bot* Robot=nullptr;float Time=0;};static std::unordered_map<AFortPlayerControllerAthena*,Hold> Holds;
    for(auto C:Net->ClientConnections){
        auto PC=C?(AFortPlayerControllerAthena*)C->PlayerController:nullptr;auto Pawn=PC?PC->MyFortPawn:nullptr;if(!PC)continue;
        auto& H=Holds[PC];Bot* Near=nullptr;
        if(Pawn && !Pawn->bActorIsBeingDestroyed && !Pawn->IsDBNO()){
            auto P=Pawn->GetProperty("bIsCrouched");auto O=Pawn->GetOffset("bIsCrouched");
            if(P && O!=uint32(-1) && (GetFromOffset<uint8>(Pawn,O)&P->GetFieldMask()))
                for(auto& B:Bots)if(B.StarkGuard && B.PostTeam==1 && !B.PostBoss && !B.Eliminated && !B.RobotOwner.Get())
                    if(auto T=B.PawnRef.Get();T && !T->bActorIsBeingDestroyed && T->IsDBNO() && Pawn->GetDistanceTo(T)<=220){Near=&B;break;}
        }
        if(Near!=H.Robot){H.Robot=Near;H.Time=0;}
        if(Near && (H.Time+=Step)>=3.f){H.Time=0;RecruitRobot(*Near,PC,"crouched beside it");}
    }
}
// A recruited robot keeps to its player and fights the other teams.
inline void UpdateOwnedRobot(Bot& B){
    auto Owner=B.RobotOwner.Get();auto PC=HumanControllerFor(Owner);auto Pawn=PC?PC->MyFortPawn:nullptr;
    B.GuardRadius=900.f;
    if(Pawn && !Pawn->bActorIsBeingDestroyed && Pawn->GetHealth()>0)B.GuardAnchor=Pawn->K2_GetActorLocation();
}

// ---- Bot reboot -------------------------------------------------------------------------------------------------
inline bool RestoreSquadBot(Bot& B,FVector Location){
    auto World=UWorld::GetWorld();auto Mode=World?(AFortGameMode*)World->AuthorityGameMode:nullptr;auto GS=Mode?(AFortGameStateAthena*)Mode->GameState:nullptr;
    if(!GS || !B.Eliminated || !B.State || !B.Controller || B.State->bActorIsBeingDestroyed || B.Controller->bActorIsBeingDestroyed)return false;
    for(auto PC:Mode->AlivePlayers)if(PC==B.Controller)return false;
    auto PawnClass=Mode->DefaultPawnClass;auto DriverClass=FindClass("AIController");
    if(!PawnClass || !DriverClass || PawnClass->GetOffset("CharacterMovement")==uint32(-1))return false;
    FTransform At{};At.Translation=Location;
    auto Pawn=(RoamingPawn*)UWorld::SpawnActor(PawnClass,At);auto Driver=(RoamingController*)UWorld::SpawnActor(DriverClass,At);
    if(!Pawn || !Driver){if(Pawn)Pawn->K2_DestroyActor();if(Driver)Driver->K2_DestroyActor();return false;}
    Bot N; // a fresh start with the same identity
    N.Controller=B.Controller;N.State=B.State;N.Driver=Driver;N.Pawn=Pawn;N.PawnRef=Pawn;
    N.DisplayName=B.DisplayName;N.FillOriginalTeam=B.FillOriginalTeam;N.DropRegion=B.DropRegion;
    std::copy(std::begin(B.OutfitParts),std::end(B.OutfitParts),N.OutfitParts);N.OutfitHero=B.OutfitHero;N.OutfitCharacter=B.OutfitCharacter;N.OutfitBackpack=B.OutfitBackpack;
    N.PickaxeSkin=B.PickaxeSkin;N.GliderSkin=B.GliderSkin;N.TrailSkin=B.TrailSkin;N.TrailRolled=B.TrailRolled;N.PickaxeDefinition=B.PickaxeDefinition;N.DefaultCosmetics=B.DefaultCosmetics;
    N.Skill=B.Skill;N.AimSkill=B.AimSkill;N.Style=B.Style;N.Pro=B.Pro;N.AimVar=B.AimVar;
    N.bLanded=N.BusPrepared=N.PoiChosen=true;N.StartMatsApplied=true;N.WoodBudget=N.StoneBudget=N.MetalBudget=0;
    N.Home=N.Target=N.LastPos=N.LandSpot=Location;N.InitialLootTime=60;
    if(B.Pawn)BotPawns.erase(B.Pawn);
    BotPawns.insert(Pawn);B=std::move(N);
    Pawn->bReplicates=true;Pawn->bReplicateMovement=true;Pawn->bAlwaysRelevant=false;Pawn->bOnlyRelevantToOwner=false;Pawn->bNetUseOwnerRelevancy=false;Pawn->NetCullDistanceSquared=625000000.f;
    if(auto Rate=Pawn->GetOffset("NetUpdateFrequency");Rate!=uint32(-1))GetFromOffset<float>(Pawn,Rate)=15.f;
    Driver->PlayerState=B.State;Driver->Possess(Pawn);
    B.Controller->MyFortPawn=Pawn;Pawn->PlayerState=B.State;Pawn->OnRep_PlayerState();
    if(auto Down=Pawn->GetFunction("SetUsesDBNO"))Pawn->Call<void>(Down,TeamKnocksEnabled());
    Pawn->bCanBeDamaged=true;Pawn->SetMaxHealth(100.f);Pawn->SetHealth(100.f);
    if(auto Max=Pawn->GetFunction("SetMaxShield"))Pawn->Call<void>(Max,100.f);
    CommitBotDamageAttribute(Pawn,"CurrentShield",0.f);
    if(B.State->HasDeathInfo()){B.State->DeathInfo.bDBNO=false;if(FDeathInfo::HasbInitialized())B.State->DeathInfo.bInitialized=false;}
    if(B.State->HasPlace()){B.State->Place=0;B.State->OnRep_Place();}
    RestoreBotOutfit(B);
    Mode->AlivePlayers.Add(B.Controller);GS->PlayersLeft=Mode->AlivePlayers.Num();GS->OnRep_PlayersLeft();
    B.State->ForceNetUpdate();Pawn->ForceNetUpdate();GS->ForceNetUpdate();
    AppendBotLog("reboot: bot teammate returned to play\n");
    return true;
}

// ---- Iron Man wears the suit ------------------------------------------------------------------------------------
inline void DressIronMan(Bot& B){
    const UObject* Suit[6]{};int Found=0;
    for(auto& Path:NeodymiumIronManPartPaths()){
        auto Part=(const UCustomCharacterPart*)LoadBotAsset(Path.c_str(),UCustomCharacterPart::StaticClass());
        AppendBotLog(("iron man: part "+std::string(Path.begin(),Path.end())+(Part?" loaded\n":" NOT loaded\n")).c_str());
        if(Part && Part->CharacterPartType<6){Suit[Part->CharacterPartType]=Part;++Found;}
    }
    if(!Suit[0] || !Suit[1]){char L[100];snprintf(L,sizeof(L),"iron man: suit incomplete (%d parts), keeping Tony Stark's outfit\n",Found);AppendBotLog(L);return;}
    Suit[3]=B.OutfitParts[3];
    std::copy(std::begin(Suit),std::end(Suit),B.OutfitParts);
    // The loadout keeps naming Tony Stark's outfit, as with a player in the suit: a pawn without an outfit is not drawn at all.
    RestoreBotOutfit(B);AppendBotLog("iron man: wearing the suit\n");
}

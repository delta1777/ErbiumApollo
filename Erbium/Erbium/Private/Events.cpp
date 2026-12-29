#include "pch.h"
#include "../Public/Events.h"
#include <thread>
#include "../../FortniteGame/Public/FortGameMode.h"

static ULONGLONG unvaultDue = 0;

void Events::HostTick()
{
    static ULONGLONG next = 0;
    auto now = GetTickCount64();
    if (now < next) return;
    next = now + 500;
    if (unvaultDue && now >= unvaultDue)
    {
        unvaultDue = 0;
        auto cls = FindObject<UClass>(L"/Game/Athena/Prototype/Blueprints/White/BP_SnowScripting.BP_SnowScripting_C");
        if (!cls) return;
        TArray<AActor*> actors;
        Utils::GetAll(cls, actors);
        auto setItem = FindObject<UFunction>(L"/Game/Athena/Prototype/Blueprints/White/BP_SnowScripting.BP_SnowScripting_C.SetUnvaultItemName");
        auto finish = FindObject<UFunction>(L"/Game/Athena/Prototype/Blueprints/White/BP_SnowScripting.BP_SnowScripting_C.PillarsConcluded");
        if (actors.Num() && actors[0] && setItem && finish)
        {
            FName name(L"DrumGun");
            actors[0]->ProcessEvent(const_cast<UFunction*>(setItem), &name);
            actors[0]->ProcessEvent(const_cast<UFunction*>(finish), &name);
        }
        actors.Free();
    }
    static bool done = false;
    if (done) return;
    wchar_t signal[100]{};
    auto n = GetEnvironmentVariableW(L"NEODYMIUM_EVENT",signal,100);
    if (!n || n >= 100) return;
    HANDLE go = OpenEventW(SYNCHRONIZE, FALSE, signal);
    if (!go) return;
    bool requested = WaitForSingleObject(go,0) == WAIT_OBJECT_0;
    CloseHandle(go);
    if (!requested) return;
    done = StartEvent();
    auto reply = std::wstring(signal) + (done ? L".ok" : L".missing");
    if (HANDLE ack = OpenEventW(EVENT_MODIFY_STATE,FALSE,reply.c_str()))
    { SetEvent(ack); CloseHandle(ack); }
}

// An event whose script is not known by its path: the first actor whose class name holds one of the words.
static AActor* FindEventActor(const std::vector<std::string>& Words)
{
    TArray<AActor*> All;
    Utils::GetAll(AActor::StaticClass(), All);
    AActor* Found = nullptr;
    for (int i = 0; i < All.Num() && !Found; ++i)
        for (const UClass* Type = All[i] ? All[i]->Class : nullptr; Type && !Found; Type = (const UClass*)Type->GetSuper())
        {
            auto Name = Type->Name.ToString();
            for (auto& Word : Words) if (Name.find(Word) != decltype(Name)::npos) Found = All[i];
        }
    All.Free();
    return Found;
}

static bool CallEvent(AActor* Target, const char* Name)
{
    auto Function = Target ? Target->GetFunction(Name) : nullptr;
    if (!Function) return false;
    uint8 Params[256]{}; // index 0, start time 0
    if (Function->GetParamsNamed().Size > sizeof(Params)) return false;
    Target->ProcessEvent(const_cast<UFunction*>(Function), Params);
    printf("[Events] %s on %s\n", Name, Target->Class->Name.ToString().c_str());
    return true;
}

static bool StartUnnamedEvent()
{
    // From 17.30 on every event is driven by a "special event script"; New Year is a timer actor on the island.
    if (VersionInfo.FortniteVersion >= 17 && CallEvent(FindEventActor({ "SpecialEventScript" }), "StartEventAtIndex")) return true;
    auto Timer = FindEventActor({ "NewYear" });
    if (!CallEvent(Timer, "startNYE")) return false;
    CallEvent(Timer, "RollStormOut");
    CallEvent(Timer, "TimeOfDaySetup");
    return true;
}

bool Events::StartEvent()
{
	if (VersionInfo.FortniteVersion < 4.4 || !UWorld::GetWorld()) return false; // no other events from what i know of?

	auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
    if (!GameMode || !GameMode->GameState) return false;
    auto Playlist = VersionInfo.FortniteVersion >= 3.5 && GameMode->HasWarmupRequiredPlayerCount() ? (GameMode->GameState->HasCurrentPlaylistInfo() ? GameMode->GameState->CurrentPlaylistInfo.BasePlaylist : GameMode->GameState->CurrentPlaylistData) : nullptr;
	
	for (auto& Event : EventsArray)
	{
		if (Event.EventVersion != VersionInfo.FortniteVersion)
			continue;

		if (Event.EventFunctions.empty())
		{
			if (StartUnnamedEvent()) return true;
			printf("[Events] No event script on this island\n");
			return false;
		}

		UObject* LoaderObject = nullptr;
		if (Event.LoaderClass)
			if (const UClass* LoaderClass = FindObject<UClass>(Event.LoaderClass))
			{
				TArray<AActor*> AllLoaders;
				Utils::GetAll(LoaderClass, AllLoaders);
				LoaderObject = AllLoaders.Num() > 0 ? AllLoaders[0] : nullptr;
				AllLoaders.Free();
			}

		UObject* ScriptingObject = nullptr;
		if (Event.ScriptingClass)
			if (const UClass* ScriptingClass = FindObject<UClass>(Event.ScriptingClass))
			{
				TArray<AActor*> AllLoaders;
				Utils::GetAll(ScriptingClass, AllLoaders);
				ScriptingObject = AllLoaders.Num() > 0 ? AllLoaders[0] : nullptr;
				AllLoaders.Free();
			}

        for (const auto& fn : Event.EventFunctions)
            if (!(fn.bIsLoaderFunction ? LoaderObject : ScriptingObject) || !FindObject<UFunction>(fn.FunctionPath))
            {
                printf("[Events] Missing target or function: %ls\n",fn.FunctionPath);
                return false;
            }
		for (auto& EventFunction : Event.EventFunctions)
		{
			const UFunction* Function = FindObject<UFunction>(EventFunction.FunctionPath);
			if (!Function)
			{
				printf("[Events] failed to find func: %ls\n", EventFunction.FunctionPath);
				continue;
			}

			UObject* Target = EventFunction.bIsLoaderFunction ? LoaderObject : ScriptingObject;
			if (Target)
			{
				if (wcsstr(EventFunction.FunctionPath, L"OnReady"))
				{
					struct { UObject* GameState; const UFortPlaylistAthena* Playlist; FGameplayTagContainer PlaylistContextTags; }
					Params{ GameMode->GameState, Playlist, Playlist && Playlist->HasGameplayTagContainer() ? Playlist->GameplayTagContainer : FGameplayTagContainer() };
					Target->ProcessEvent(const_cast<UFunction*>(Function), &Params);
				}
				else if (wcsstr(EventFunction.FunctionPath, L"StartEventAtIndex"))
				{
					uint8 Start[256]{}; // index 0
					Target->ProcessEvent(const_cast<UFunction*>(Function), Start);
				}
				else
				{
					float fr = 0.f;
					Target->ProcessEvent(const_cast<UFunction*>(Function), &fr);
				}
			}

			if (VersionInfo.FortniteVersion == 8.51 && ScriptingObject && !EventFunction.bIsLoaderFunction)
			{
unvaultDue = GetTickCount64() + 180000;
			}
		}

		if (VersionInfo.FortniteVersion >= 16.00)
		{
			for (auto& UncastedPC : GameMode->AlivePlayers)
			{
				auto PlayerController = (AFortPlayerControllerAthena*)UncastedPC;

				auto PickaxeInstance = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry)
					{
						return entry.ItemDefinition->Cast<UFortWeaponMeleeItemDefinition>();
					}, FFortItemEntry::Size());

				if (PickaxeInstance)
					PlayerController->WorldInventory->Remove(PickaxeInstance->ItemGuid);

				auto EventModeActivator = FindObject<UFortItemDefinition>(L"/EventMode/Items/WID_EventMode_Activator.WID_EventMode_Activator");

				if (EventModeActivator) PlayerController->WorldInventory->GiveItem(EventModeActivator);
			}
		}

		printf("[Events] Started!\n");
		return true;
	}

	printf("[Events] Build does not have an event.\n");
    return false;
}
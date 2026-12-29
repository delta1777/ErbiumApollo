#pragma once
// Pings and map marks (AthenaMarkerComponent). Every player's server side component holds the marks that player sees,
// as a replicated list. Taking a mark away is asked for by its ID; what the game's own code leaves behind goes here.
// Some builds (23.20) ship with the server half of adding a mark cut out: then nobody else sees it and it cannot be taken
// away. After the game's own code has run, a mark that is missing from the lists is added here.
// The server also marks the nearest free Reboot Van for a squad that carries a card.
#include "../../Erbium/Private/SpectraBots/ApolloMatchPolicy.h"

namespace NeodymiumMapMarks
{
	struct FId { int32 Player = -1, Instance = -1; bool operator==(const FId& O) const { return Player == O.Player && Instance == O.Instance; } };
	inline void (*RemoveOG)(UObject*, FFrame&) = nullptr;
	inline void (*AddOG)(UObject*, FFrame&) = nullptr;
	inline uint32 Stream = -1, List = -1, Id = -1, Owner = -1, Size = 0;

	inline bool Ready()
	{
		static int State = 0;
		if (State)
			return State == 1;
		State = 2;
		auto Class = FindClass("AthenaMarkerComponent");
		auto Container = FindStruct("FortWorldMarkerContainer"), Data = FindStruct("FortWorldMarkerData");
		if (!Class || !Container || !Data)
			return false;
		Stream = Class->GetDefaultObj()->GetOffset("MarkerStream"); List = Container->GetOffset("Markers");
		Id = Data->GetOffset("MarkerID"); Owner = Data->GetOffset("Owner"); Size = Data->GetPropertiesSize();
		for (auto Offset : { Stream, List, Id, Owner })
			if (Offset == uint32(-1))
				return false;
		State = 1;
		return true;
	}
	inline UObject* ComponentOf(const AFortPlayerControllerAthena* PC)
	{
		static auto Class = FindClass("AthenaMarkerComponent");
		return Class && PC ? (UObject*)PC->GetComponentByClass(Class) : nullptr;
	}

	inline int Forget(AFortPlayerControllerAthena* PC, const FId& Mark, const UObject* By)
	{
		auto Component = Ready() ? ComponentOf(PC) : nullptr;
		if (!Component)
			return 0;
		auto Container = (uint8*)Component + Stream;
		auto& Marks = GetFromOffset<TArray<uint8>>(Container, List);
		int Gone = 0;
		for (int32 I = Marks.Num() - 1; I >= 0; --I)
		{
			auto Entry = &Marks.Get(I, Size);
			if (GetFromOffset<FId>(Entry, Id) == Mark && (!By || GetFromOffset<UObject*>(Entry, Owner) == By))
				Marks.Remove(I, Size), ++Gone;
		}
		if (Gone)
			((FFastArraySerializer*)Container)->MarkArrayDirty(), PC->ForceNetUpdate();
		return Gone;
	}

	inline void Remove(UObject* Context, FFrame& Stack)
	{
		const FId Mark = Stack.Locals ? *(FId*)Stack.Locals : FId{};
		if (RemoveOG)
			RemoveOG(Context, Stack);
		auto Mine = (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();
		auto State = Mine ? (AFortPlayerStateAthena*)Mine->PlayerState : nullptr;
		auto World = UWorld::GetWorld();
		auto Net = World ? (UNetDriver*)World->NetDriver : nullptr;
		if (!State || !Net)
			return;
		int Left = Forget(Mine, Mark, nullptr);
		for (auto Connection : Net->ClientConnections)
			if (auto PC = Connection ? (AFortPlayerControllerAthena*)Connection->PlayerController : nullptr; PC && PC != Mine)
				if (auto Other = (AFortPlayerStateAthena*)PC->PlayerState; Other && Other->TeamIndex == State->TeamIndex)
					Left += Forget(PC, Mark, State);
		static int Told = 0;
		if (Told++ < 12)
			printf("[Marks] mark %d/%d taken away, %d entries were left by the game\n", Mark.Player, Mark.Instance, Left);
	}

	constexpr int32 FirstOwn = 1000000; // the server's own marks have IDs from here on
	struct FAsked { FId Id; uint8 Type = 1; uint8 Base[24]{}, Offset[24]{}, Normal[24]{}; UObject* Item = nullptr; AActor* Actor = nullptr; bool Squad = true, Hovered = false; uint8 Ping = 0; };
	inline uint32 Vec() { return VersionInfo.EngineVersion >= 5.0 ? 24 : 12; }
	inline uint32 AnyOf(const UStruct* Struct, const char* A, const char* B) { auto At = Struct->GetOffset(A); return At != uint32(-1) ? At : Struct->GetOffset(B); }
	inline int32 PlayerIdOf(const AFortPlayerStateAthena* State)
	{
		static const uint32 At = State->GetOffset("PlayerId"), Old = State->GetOffset("PlayerID");
		return At != uint32(-1) ? GetFromOffset<int32>(State, At) : Old != uint32(-1) ? GetFromOffset<int32>(State, Old) : -1;
	}
	inline int32 Find(UObject* Component, const FId& Mark)
	{
		auto& Marks = GetFromOffset<TArray<uint8>>((uint8*)Component + Stream, List);
		for (int32 I = 0; I < Marks.Num(); ++I)
			if (GetFromOffset<FId>(&Marks.Get(I, Size), Id) == Mark)
				return I;
		return -1;
	}

	// Writes one mark into the list one player sees.
	inline bool Write(AFortPlayerControllerAthena* PC, AFortPlayerStateAthena* By, const FAsked& Mark)
	{
		auto Component = Ready() ? ComponentOf(PC) : nullptr;
		static auto Data = FindStruct("FortWorldMarkerData");
		static auto Info = FindStruct("MarkedActorDisplayInfo");
		static const uint32 Type = Data->GetOffset("MarkerType"), Base = AnyOf(Data, "BasePosition", "WorldPosition"), Offset = AnyOf(Data, "BasePositionOffset", "WorldPositionOffset"),
			Normal = Data->GetOffset("WorldNormal"), Item = Data->GetOffset("ItemDefinition"), Actor = Data->GetOffset("MarkedActor"), ActorClass = Data->GetOffset("MarkedActorClass"),
			Squad = Data->GetOffset("bIncludeSquad"), Hovered = Data->GetOffset("bUseHoveredMarkerDetail"), Ping = Data->GetOffset("PingCommand"),
			Custom = Data->GetOffset("CustomDisplayInfo"), Name = Info ? Info->GetOffset("DisplayName") : uint32(-1);
		if (!Component || !By || Size > 0x400 || Type == uint32(-1) || Base == uint32(-1) || Find(Component, Mark.Id) >= 0)
			return false;
		alignas(16) uint8 New[0x400]{};
		auto Head = (FFastArraySerializerItem*)New;
		Head->ReplicationID = Head->ReplicationKey = Head->MostRecentArrayReplicationKey = -1;
		GetFromOffset<FId>(New, Id) = Mark.Id; GetFromOffset<UObject*>(New, Owner) = By; New[Type] = Mark.Type;
		memcpy(New + Base, Mark.Base, Vec());
		if (Offset != uint32(-1)) memcpy(New + Offset, Mark.Offset, Vec());
		if (Normal != uint32(-1)) memcpy(New + Normal, Mark.Normal, Vec());
		if (Item != uint32(-1)) GetFromOffset<UObject*>(New, Item) = Mark.Item;
		// Newer builds hold the actor weakly, right before its class; older ones by path, which the position stands in for.
		if (Mark.Actor && Actor != uint32(-1) && ActorClass > Actor && ActorClass - Actor <= 0x10) GetFromOffset<FWeakObjectPtr>(New, Actor) = FWeakObjectPtr(Mark.Actor);
		if (Squad != uint32(-1)) New[Squad] = Mark.Squad;
		if (Hovered != uint32(-1)) New[Hovered] = Mark.Hovered;
		if (Ping != uint32(-1)) New[Ping] = Mark.Ping;
		if (Custom != uint32(-1) && Name != uint32(-1))
		{
			static FText Empty = UKismetTextLibrary::Conv_StringToText(FString(L"")); // a text is never a null pointer
			GetFromOffset<FText>(New, Custom + Name) = Empty;
		}
		auto Container = (uint8*)Component + Stream;
		auto& Marks = GetFromOffset<TArray<uint8>>(Container, List);
		for (int32 I = Marks.Num() - 1; I >= 0; --I)
			if (auto Entry = &Marks.Get(I, Size); ApolloMatch::ReplacesMark(GetFromOffset<UObject*>(Entry, Owner) == By, Entry[Type] == Mark.Type, GetFromOffset<FId>(Entry, Id).Instance >= FirstOwn, Mark.Id.Instance >= FirstOwn))
				Marks.Remove(I, Size);
		Marks.Add(*New, Size);
		((FFastArraySerializer*)Container)->MarkItemDirty(*(FFastArraySerializerItem*)&Marks.Get(Marks.Num() - 1, Size));
		PC->ForceNetUpdate();
		return true;
	}

	// What the player's game asks for: a mark for them and, usually, their squad.
	inline void Added(UObject* Context, FFrame& Stack)
	{
		static auto Request = FindStruct("FortClientMarkerRequest");
		static const uint32 Instance = Request ? Request->GetOffset("InstanceID") : -1, Type = Request ? Request->GetOffset("MarkerType") : -1, Base = Request ? AnyOf(Request, "BasePosition", "WorldPosition") : -1,
			Offset = Request ? AnyOf(Request, "BasePositionOffset", "WorldPositionOffset") : -1, Normal = Request ? Request->GetOffset("WorldNormal") : -1, Actor = Request ? Request->GetOffset("MarkedActor") : -1,
			Item = Request ? Request->GetOffset("ItemDefinition") : -1, Squad = Request ? Request->GetOffset("bIncludeSquad") : -1, Hovered = Request ? Request->GetOffset("bUseHoveredMarkerDetail") : -1, Ping = Request ? Request->GetOffset("PingCommand") : -1;
		FAsked Mark;
		const auto In = Stack.Locals;
		const bool Known = In && Ready() && Instance != uint32(-1) && Type != uint32(-1) && Base != uint32(-1);
		if (Known)
		{
			Mark.Id.Instance = GetFromOffset<int32>(In, Instance); Mark.Type = In[Type]; memcpy(Mark.Base, In + Base, Vec());
			if (Offset != uint32(-1)) memcpy(Mark.Offset, In + Offset, Vec());
			if (Normal != uint32(-1)) memcpy(Mark.Normal, In + Normal, Vec());
			if (Actor != uint32(-1)) Mark.Actor = GetFromOffset<AActor*>(In, Actor);
			if (Item != uint32(-1)) Mark.Item = GetFromOffset<UObject*>(In, Item);
			if (Squad != uint32(-1)) Mark.Squad = In[Squad] & 1;
			if (Hovered != uint32(-1)) Mark.Hovered = In[Hovered] & (Hovered == Squad ? 2 : 1);
			if (Ping != uint32(-1)) Mark.Ping = In[Ping];
		}
		if (AddOG)
			AddOG(Context, Stack);
		auto Mine = (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();
		auto State = Mine ? (AFortPlayerStateAthena*)Mine->PlayerState : nullptr;
		auto World = UWorld::GetWorld();
		auto Net = World ? (UNetDriver*)World->NetDriver : nullptr;
		if (!Known || !State || !Net || Mark.Id.Instance < 0 || Mark.Id.Instance >= FirstOwn)
			return;
		Mark.Id.Player = PlayerIdOf(State);
		if (Mark.Id.Player < 0 || !Write(Mine, State, Mark)) // the game did it itself
			return;
		int Told = 1;
		if (Mark.Squad)
			for (auto Connection : Net->ClientConnections)
				if (auto PC = Connection ? (AFortPlayerControllerAthena*)Connection->PlayerController : nullptr; PC && PC != Mine)
					if (auto Other = (AFortPlayerStateAthena*)PC->PlayerState; Other && Other->TeamIndex == State->TeamIndex)
						Told += Write(PC, State, Mark);
		static int Lines = 0;
		if (Lines++ < 12)
			printf("[Marks] mark %d/%d of type %d put for %d player(s)\n", Mark.Id.Player, Mark.Id.Instance, Mark.Type, Told);
	}

	// A mark on something in the world for one player. The ID is what takes it away again.
	inline FId Put(AFortPlayerControllerAthena* PC, AActor* Target)
	{
		auto State = PC ? (AFortPlayerStateAthena*)PC->PlayerState : nullptr;
		if (!State || !Target || !Ready())
			return {};
		static int32 Next = FirstOwn;
		FAsked Mark;
		Mark.Id = { PlayerIdOf(State), Next++ }; Mark.Actor = Target; Mark.Squad = false;
		const FVector At = Target->K2_GetActorLocation(), Up(0, 0, 1);
		memcpy(Mark.Base, &At, Vec()); memcpy(Mark.Normal, &Up, Vec());
		return Mark.Id.Player >= 0 && Write(PC, State, Mark) ? Mark.Id : FId{};
	}

	inline void Hook()
	{
		if (auto Class = FindClass("AthenaMarkerComponent"))
			if (auto Function = Class->GetDefaultObj()->GetFunction("ServerRemoveMapMarker"); Function && Ready())
			{
				Utils::ExecHook(Function, Remove, RemoveOG);
				if (auto Add = Class->GetDefaultObj()->GetFunction("ServerAddMapMarker"))
					Utils::ExecHook(Add, Added, AddOG);
			}
	}
}

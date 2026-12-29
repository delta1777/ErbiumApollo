#pragma once
// Marks on players that the whole squad sees through walls (Chapter 2's Shakedown). The game's blueprint asks the
// server to mark the rest of the shaken-down player's squad, but the server half of that request is stripped from the
// game's code. The lists themselves are replicated and the player's game still draws them, so the server fills them.
#include "../../Erbium/Private/SpectraBots/ApolloMatchPolicy.h"

namespace NeodymiumMarks
{
	struct FList
	{
		const char* Property; const char* Array; const char* Entry; const char* Data;
		uint32 At = 0, Entries = 0, EntrySize = 0, DataSize = 0;
		uint32 Actor = 0, Start = 0, End = 0, Body = 0, Group = 0, Duration = 0, Step = 0, Share = 0;
		int State = 0; // 0 new, 1 ready, 2 not in this build

		bool Ready(const UObject* Component)
		{
			if (State)
				return State == 1;
			State = 2;
			auto A = FindStruct(Array), E = FindStruct(Entry), D = FindStruct(Data);
			if (!A || !E || !D)
				return false;
			At = Component->GetOffset(Property); Entries = A->GetOffset("Entries");
			EntrySize = E->GetPropertiesSize(); DataSize = D->GetPropertiesSize();
			Actor = E->GetOffset("Actor"); Start = E->GetOffset("StartTime"); End = E->GetOffset("EndTime"); Body = E->GetOffset("Data");
			Group = D->GetOffset("GroupIdentifier"); Duration = D->GetOffset("Duration"); Step = D->GetOffset("StepTime"); Share = D->GetOffset("ShareActorWith");
			for (auto Offset : { At, Entries, Actor, Start, End, Body, Group, Duration, Step, Share })
				if (Offset == uint32(-1))
					return false;
			if (EntrySize > 0x400 || DataSize > 0x300 || Body + DataSize > EntrySize)
				return false;
			State = 1;
			return true;
		}
	};
	inline FList Indicated{ "IndicatedActorList", "IndicatedActorInfoArray", "IndicatedActorInfoEntry", "IndicatedActorData" };
	inline FList Stenciled{ "StenciledActorList", "StenciledActorInfoArray", "StenciledActorInfoEntry", "StenciledActorData" };

	inline UObject* ComponentOf(const AFortPlayerControllerAthena* PC)
	{
		static auto Class = FindClass("FortControllerComponent_IndicatedActorManagement");
		return Class && PC ? (UObject*)PC->GetComponentByClass(Class) : nullptr;
	}
	inline TArray<uint8>& EntriesOf(UObject* Component, const FList& List) { return GetFromOffset<TArray<uint8>>(Component, List.At + List.Entries); }
	inline FFastArraySerializer* ArrayOf(UObject* Component, const FList& List) { return (FFastArraySerializer*)((uint8*)Component + List.At); }

	template <typename Fn>
	void ForEachPlayer(Fn&& Do)
	{
		auto World = UWorld::GetWorld();
		if (auto Net = World ? (UNetDriver*)World->NetDriver : nullptr)
			for (auto Connection : Net->ClientConnections)
				if (auto PC = Connection ? (AFortPlayerControllerAthena*)Connection->PlayerController : nullptr)
					Do(PC);
	}

	inline void RemoveAt(UObject* Component, const FList& List, int32 Index)
	{
		auto& Entries = EntriesOf(Component, List);
		GetFromOffset<TArray<wchar_t>>(&Entries.Get(Index, List.EntrySize), List.Body + List.Group).Free();
		Entries.Remove(Index, List.EntrySize);
	}

	// Marks whose time is over, or whose player has left the match, go off the lists.
	inline void Tick()
	{
		static ULONGLONG Next = 0;
		const auto Now = GetTickCount64();
		if (Now < Next)
			return;
		Next = Now + 250;
		if (Indicated.State != 1 && Stenciled.State != 1)
			return;
		const float Time = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
		ForEachPlayer([&](AFortPlayerControllerAthena* PC)
		{
			auto Component = ComponentOf(PC);
			if (!Component)
				return;
			for (auto List : { &Indicated, &Stenciled })
			{
				if (List->State != 1)
					continue;
				auto& Entries = EntriesOf(Component, *List);
				bool Changed = false;
				for (int32 I = Entries.Num() - 1; I >= 0; --I)
				{
					auto Entry = &Entries.Get(I, List->EntrySize);
					auto Actor = GetFromOffset<AActor*>(Entry, List->Actor);
					if (ApolloMatch::MarkOver(Actor && !Actor->bActorIsBeingDestroyed, Time, GetFromOffset<float>(Entry, List->End)))
						RemoveAt(Component, *List, I), Changed = true;
				}
				if (Changed)
					ArrayOf(Component, *List)->MarkArrayDirty(), PC->ForceNetUpdate();
			}
		});
	}

	inline void Add(FList& List, AFortPlayerControllerAthena* Instigator, const TArray<AActor*>& Actors, const uint8* Data, bool AllowOwner, bool Replace)
	{
		auto Own = Instigator ? (AFortPlayerStateAthena*)Instigator->PlayerState : nullptr;
		auto Mine = ComponentOf(Instigator);
		if (!Own || !Mine || !List.Ready(Mine))
			return;
		const float Time = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
		const float Duration = GetFromOffset<float>(Data, List.Duration), Step = GetFromOffset<float>(Data, List.Step);
		const uint8 Share = GetFromOffset<uint8>(Data, List.Share);
		auto& Group = GetFromOffset<TArray<wchar_t>>(Data, List.Group);
		int Marked = 0, Seen = 0;
		ForEachPlayer([&](AFortPlayerControllerAthena* PC)
		{
			auto PS = (AFortPlayerStateAthena*)PC->PlayerState;
			auto Component = PS && ApolloMatch::SeesMark(Share, PC == Instigator, PS->TeamIndex == Own->TeamIndex) ? ComponentOf(PC) : nullptr;
			if (!Component)
				return;
			auto& Entries = EntriesOf(Component, List);
			int Order = 0;
			for (int32 K = 0; K < Actors.Num(); ++K)
			{
				// The list is made of the squad's pawns: one that has already been eliminated has none, and leaves a gap.
				auto Actor = Actors[K];
				if (!Actor || Actor->bActorIsBeingDestroyed || (!AllowOwner && Actor == (AActor*)PC->MyFortPawn))
					continue;
				if (Replace)
					for (int32 I = Entries.Num() - 1; I >= 0; --I)
						if (GetFromOffset<AActor*>(&Entries.Get(I, List.EntrySize), List.Actor) == Actor)
							RemoveAt(Component, List, I);
				uint8 New[0x400]{};
				auto Head = (FFastArraySerializerItem*)New;
				Head->ReplicationID = Head->ReplicationKey = Head->MostRecentArrayReplicationKey = -1;
				memcpy(New + List.Body, Data, List.DataSize);
				auto& Text = GetFromOffset<TArray<wchar_t>>(New, List.Body + List.Group);
				new (&Text) TArray<wchar_t>();
				for (int32 C = 0; C < Group.Num(); ++C)
					Text.Add(Group[C]);
				GetFromOffset<AActor*>(New, List.Actor) = Actor;
				GetFromOffset<float>(New, List.Start) = Time + Step * Order;
				GetFromOffset<float>(New, List.End) = Time + Step * Order + Duration;
				Entries.Add(*New, List.EntrySize);
				ArrayOf(Component, List)->MarkItemDirty(*(FFastArraySerializerItem*)&Entries.Get(Entries.Num() - 1, List.EntrySize));
				++Order; ++Marked;
			}
			if (Order)
				++Seen, PC->ForceNetUpdate();
		});
		printf("[Marks] %s: %d asked, %d entries for %d player(s), %.1f s\n", List.Property, Actors.Num(), Marked, Seen, Duration);
	}

	// Both blueprint requests: controller, actors, how to draw them, then flags whose set differs between builds.
	inline void Request(FFrame& Stack, FList& List)
	{
		AFortPlayerControllerAthena* Instigator = nullptr;
		TArray<AActor*> Actors;
		alignas(16) uint8 Data[0x400]{};
		bool AllowOwner = false, Replace = false;

		std::vector<std::string> Flags;
		for (auto& Param : Stack.GetCurrentNativeFunction()->GetParamsNamed().NameOffsetMap)
			if (Param.Name[0] == 'b')
				Flags.push_back(Param.Name.c_str());
		Stack.StepCompiledIn(&Instigator);
		Stack.StepCompiledIn(&Actors);
		Stack.StepCompiledIn(Data);
		for (auto& Name : Flags)
		{
			bool Value = false;
			Stack.StepCompiledIn(&Value);
			if (Name == "bAllowOwningPlayer") AllowOwner = Value;
			if (Name == "bReplaceExistingEntry") Replace = Value;
		}
		Stack.IncrementCode();
		Add(List, Instigator, Actors, Data, AllowOwner, Replace);
		if (List.State == 1)
			GetFromOffset<TArray<wchar_t>>(Data, List.Group).Free();
		Actors.Free();
	}
	inline void AddIndicated(UObject*, FFrame& Stack) { Request(Stack, Indicated); }
	inline void AddStenciled(UObject*, FFrame& Stack) { Request(Stack, Stenciled); }

	inline void Hook()
	{
		if (auto Library = DefaultObjImpl("FortIndicatedActorManagementLibrary"))
		{
			Utils::ExecHook(Library->GetFunction("AddActorsToIndicatedList"), AddIndicated);
			Utils::ExecHook(Library->GetFunction("AddActorsToStenciledList"), AddStenciled);
		}
	}
}

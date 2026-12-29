#pragma once
// Reality Augments (Chapter 4 Season 1). The game hands out the right to choose by itself, but the part of the server
// that draws the two cards is stripped: the button lit up and pressing it did nothing. The cards on offer are a
// replicated list, so the server draws them here, and gives the chosen one when the game's own code does not.
#include "../../Erbium/Private/SpectraBots/ApolloMatchPolicy.h"

namespace NeodymiumAugments
{
	inline uint32 Pending = -1, Choices = -1, Rerolls = -1;
	inline const UClass* Native = nullptr;
	inline void (*GrantOG)(UObject*, FFrame&) = nullptr;
	inline void (*RerollOG)(UObject*, FFrame&) = nullptr;
	inline std::unordered_map<UObject*, std::vector<const UObject*>> Taken; // by component: what this player already has

	inline uint32 CardAt = -1, Size = 0;
	inline bool Supported() { return Native && Pending != uint32(-1) && Choices != uint32(-1) && CardAt != uint32(-1) && Size >= 8 && Size <= 0x100; }
	// One card on offer: PlayerAugmentChoiceDatum, the definition and a tag container (two arrays, both empty here).
	inline TArray<uint8>& Offer(UObject* Component) { return GetFromOffset<TArray<uint8>>(Component, Choices); }
	inline const UObject* CardOf(UObject* Component, int32 Index) { return GetFromOffset<const UObject*>(&Offer(Component).Get(Index, Size), CardAt); }
	inline void Clear(TArray<uint8>& Cards)
	{
		while (Cards.Num() > 0)
			Cards.Remove(Cards.Num() - 1, Size);
	}

	// The cards of this build, already loaded with the match's augment tables.
	inline const std::vector<const UObject*>& Deck()
	{
		static std::vector<const UObject*> Cards;
		static UWorld* Of = nullptr;
		static ULONGLONG Next = 0;
		if (Of != UWorld::GetWorld() || (Cards.empty() && GetTickCount64() >= Next))
		{
			Of = UWorld::GetWorld(); Next = GetTickCount64() + 5000; Cards.clear();
			if (auto Type = FindClass("FortPlayerAugmentItemDefinition"))
				for (int I = 0; I < TUObjectArray::Num(); ++I)
				{
					auto Object = (const UObject*)TUObjectArray::GetObjectByIndex(I);
					if (Object && Object->Class && !Object->IsDefaultObject() && Object->IsA(Type) && Object->Name.ToString().starts_with("PAID_"))
						Cards.push_back(Object);
				}
			printf("[Augments] %d cards in this match\n", int(Cards.size()));
		}
		return Cards;
	}

	inline void Replicate(AFortPlayerControllerAthena* PC, UObject* Component, const char* Notify)
	{
		if (auto Rep = Component->GetFunction(Notify); Rep && Rep->GetParamsNamed().Size == 0)
			Component->ProcessEvent(Rep, nullptr);
		PC->ForceNetUpdate();
	}

	inline void Draw(AFortPlayerControllerAthena* PC, UObject* Component, const std::vector<const UObject*>& Not)
	{
		std::vector<const UObject*> Left;
		auto& Have = Taken[Component];
		for (auto Card : Deck())
			if (std::find(Have.begin(), Have.end(), Card) == Have.end() && std::find(Not.begin(), Not.end(), Card) == Not.end())
				Left.push_back(Card);
		if (Left.size() < 2)
			return;
		const int A = rand() % int(Left.size());
		const int B = (A + 1 + rand() % (int(Left.size()) - 1)) % int(Left.size());
		auto& Cards = Offer(Component);
		Clear(Cards);
		for (auto Card : { Left[A], Left[B] })
		{
			alignas(16) uint8 New[0x100]{};
			GetFromOffset<const UObject*>(New, CardAt) = Card;
			Cards.Add(*New, Size);
		}
		Replicate(PC, Component, "OnRep_ReplicatedAugmentChoices");
		printf("[Augments] offered %s or %s\n", Left[A]->Name.ToString().c_str(), Left[B]->Name.ToString().c_str());
	}

	inline const UObject* Soft(const UObject* Card, const char* Name, const UClass* Class)
	{
		const auto At = Card->GetOffset(Name);
		if (At == uint32(-1))
			return nullptr;
		auto& Ref = GetFromOffset<TSoftObjectPtr<UObject>>(Card, At);
		if (auto Loaded = Ref.Get())
			return Loaded;
		auto Path = Ref.PathString();
		return Path.empty() || Path == L"None" ? nullptr : SDK::StaticLoadObject(Path.c_str(), Class);
	}

	inline void Grant(UObject* Context, FFrame& Stack)
	{
		auto Card = Stack.Locals ? *(const UObject**)Stack.Locals : nullptr;
		auto PC = (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();
		auto State = PC ? (AFortPlayerStateAthena*)PC->PlayerState : nullptr;
		auto& Count = GetFromOffset<uint8>(Context, Pending);
		const uint8 Before = Count;
		bool Offered = false;
		for (int32 I = 0; I < Offer(Context).Num(); ++I)
			Offered |= CardOf(Context, I) == Card;
		if (!Card || !State || !Before || !Offered)
		{
			Stack.IncrementCode();
			return;
		}
		if (GrantOG)
			GrantOG(Context, Stack);
		const bool ByGame = Count < Before;
		if (!ByGame)
		{
			--Count;
			if (auto ASC = State->AbilitySystemComponent)
			{
				if (auto Set = Soft(Card, "AbilitySet", FindClass("FortAbilitySet")))
					ASC->GiveAbilitySet((const UFortAbilitySet*)Set);
				if (auto Effect = Soft(Card, "GameplayEffect", UClass::StaticClass()))
					ASC->BP_ApplyGameplayEffectToSelf((const UClass*)Effect, 1.f, ASC->MakeEffectContext());
			}
		}
		Taken[Context].push_back(Card);
		Clear(Offer(Context));
		Replicate(PC, Context, "OnRep_ReplicatedAugmentChoices");
		Replicate(PC, Context, "OnRep_ReplicatedNumPendingAugmentsToGrant");
		printf("[Augments] gave %s, %s, %d left to choose\n", Card->Name.ToString().c_str(), ByGame ? "by the game" : "by the server", int(Count));
	}

	inline void Reroll(UObject* Context, FFrame& Stack)
	{
		Stack.IncrementCode();
		auto PC = (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();
		if (!PC || !GetFromOffset<uint8>(Context, Pending))
			return;
		if (Rerolls != uint32(-1))
		{
			auto& Free = GetFromOffset<uint8>(Context, Rerolls);
			if (!Free)
				return;
			--Free;
		}
		std::vector<const UObject*> Old;
		for (int32 I = 0; I < Offer(Context).Num(); ++I)
			Old.push_back(CardOf(Context, I));
		Draw(PC, Context, Old);
	}

	inline void Tick()
	{
		static ULONGLONG Next = 0;
		const auto Now = GetTickCount64();
		if (!Native || Now < Next)
			return;
		Next = Now + 500;
		static UWorld* Of = nullptr;
		if (Of != UWorld::GetWorld())
			Of = UWorld::GetWorld(), Taken.clear();
		auto Net = Of ? (UNetDriver*)Of->NetDriver : nullptr;
		if (Net && Supported())
			for (auto Connection : Net->ClientConnections)
				if (auto PC = Connection ? (AFortPlayerControllerAthena*)Connection->PlayerController : nullptr)
					if (auto Component = (UObject*)PC->GetComponentByClass(Native); Component && GetFromOffset<uint8>(Component, Pending) && Offer(Component).Num() == 0)
						Draw(PC, Component, {});
	}

	inline void Hook()
	{
		if (VersionInfo.FortniteVersion < 23 || VersionInfo.FortniteVersion >= 24)
			return;
		Native = FindClass("FortControllerComponent_AugmentGrantingSystem");
		auto Default = Native ? Native->GetDefaultObj() : nullptr;
		if (!Default)
			return;
		Pending = Default->GetOffset("ReplicatedNumPendingAugmentsToGrant");
		Choices = Default->GetOffset("ReplicatedAugmentChoices");
		Rerolls = Default->GetOffset("NumFreeRerolls");
		if (auto Datum = FindStruct("PlayerAugmentChoiceDatum"))
			CardAt = Datum->GetOffset("ItemDef"), Size = Datum->GetPropertiesSize();
		if (!Supported())
			return;
		Utils::ExecHook(Default->GetFunction("ServerGrantAugment"), Grant, GrantOG);
		Utils::ExecHook(Default->GetFunction("ServerRequestReroll"), Reroll, RerollOG);
	}
}

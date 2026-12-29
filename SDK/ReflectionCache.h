#pragma once
#include <cstdint>
#include <cstdlib>

// Remembers which field a name leads to in a class. The game keeps no index for this: every lookup makes a name and
// walks all fields of the class and its parents, and the bots do hundreds of such lookups per frame.
namespace NeodymiumReflection
{
	// The class a result belongs to. The game can free a class and put another one at the same address, so the
	// object index, the name and the head of the field list have to match as well.
	struct Owner
	{
		const void* Object;
		const void* Fields;
		int32_t Index;
		int32_t Name;
		bool operator==(const Owner& O) const { return Object == O.Object && Fields == O.Fields && Index == O.Index && Name == O.Name; }
	};

	// The text and what is looked for (a function, or a property of some type) make the key.
	inline uint64_t Key(const char* Name, uint64_t Kind)
	{
		uint64_t H = 14695981039346656037ull ^ (Kind * 0x9E3779B97F4A7C15ull);
		for (; *Name; ++Name) { H ^= (unsigned char)*Name; H *= 1099511628211ull; }
		return H;
	}

	class Table
	{
		static constexpr uint32_t Slots = 16384; // power of two
		struct Entry { Owner Of; uint64_t Key; const void* Field; };
		Entry* Entries = nullptr;

		static uint32_t Slot(const Owner& Of, uint64_t Key)
		{
			uint64_t H = (Key ^ uint64_t(Of.Object)) * 0x9E3779B97F4A7C15ull;
			return uint32_t(H >> 40) & (Slots - 1);
		}

	public:
		// True when the answer is known; Field is null when the class has no such field.
		bool Find(const Owner& Of, uint64_t Key, const void*& Field) const
		{
			if (!Entries) return false;
			auto& E = Entries[Slot(Of, Key)];
			if (E.Key != Key || !(E.Of == Of)) return false;
			Field = E.Field;
			return true;
		}

		void Store(const Owner& Of, uint64_t Key, const void* Field)
		{
			if (!Entries) Entries = (Entry*)calloc(Slots, sizeof(Entry));
			if (Entries) Entries[Slot(Of, Key)] = { Of, Key, Field };
		}
	};

	// One table per thread, so no locks. It is left to the process on exit: the game's own memory may be gone by then.
	inline Table& Fields()
	{
		thread_local Table* T = new Table();
		return *T;
	}
}

#pragma once
// Where a soft object pointer keeps its path from Fortnite 23 (UE 5.1) on: a 4-byte package name, a 4-byte asset name,
// then the sub-path string. Up to UE 5.2 a 4-byte tag follows the 8-byte weak pointer, and the path starts at the next
// multiple of 8 because of its string; UE 5.3 dropped the tag.
struct SoftPathLayout { int Package, Asset, SubPath, Size; };
constexpr SoftPathLayout SoftPathLayoutFor(double EngineVersion)
{
	return EngineVersion < 5.3 ? SoftPathLayout{ 0x10, 0x14, 0x18, 0x28 } : SoftPathLayout{ 0x8, 0xC, 0x10, 0x20 };
}
// Walks an array whose entries take Step bytes in the running game, which can differ from sizeof(T) here. A plain
// range-for over soft pointers read every entry after the first from the wrong place from UE 5.3 on, so bots there
// got one part of their outfit and kept the default body.
template<class T> struct SteppedRange
{
	unsigned char* Data; int Count, Step;
	struct It
	{
		unsigned char* At; int Step;
		T& operator*() const { return *(T*)At; }
		It& operator++() { At += Step; return *this; }
		bool operator!=(const It& O) const { return At != O.At; }
	};
	It begin() const { return { Data, Step }; }
	It end() const { return { Data + (long long)Count * Step, Step }; }
};

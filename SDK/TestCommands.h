#pragma once
// Test mode for developers: lets a script drive the game and the match server from inside, with no screen, mouse
// or keyboard. Off unless the process was started with NEODYMIUM_TEST=1 (the launcher's --test argument sets it).
// A script writes lines to %LOCALAPPDATA%\NeodymiumGame\test\<pid>.cmd; the answer goes to <pid>.out, and every
// finished file ends with "== done". One command per line, parts separated by '|':
//   world                              map, controller, pawn and position
//   objects|class part|name part|max   live objects
//   props|object[|name part]           properties with offset, size and value
//   funcs|object[|name part]           functions
//   list|object|array property|element size
//   fields|class or struct[|name part] its own properties with offset, size and flags
//   get|object|property                one value        set|object|property|value
//   call|object|function|value...      any game function; prints its parameters afterwards
//   click|name part                    press a visible CommonUI button
//   buttons  texts                     visible buttons / texts
//   key|virtual key code|1 or 0        a key or mouse button for this game's own window
//   console|command                    console command
// object: #index, /Path/Name.Name, or Class:NamePart (first live match).
// value:  i:1 f:1.5 b:1 y:3 n:Name s:Text o:<object> v:x,y,z h:hexbytes
// Include after the SDK.
#include <Windows.h>
#include <cstdio>
#include <string>
#include <vector>

namespace NeodymiumTest
{
	using namespace SDK;

	inline bool On()
	{
		static const bool Value = [] { wchar_t B[8]{}; return GetEnvironmentVariableW(L"NEODYMIUM_TEST", B, 8) == 1 && B[0] == L'1'; }();
		return Value;
	}
	inline const std::wstring& FileBase()
	{
		static const std::wstring Value = [] {
			wchar_t B[MAX_PATH]{}; GetEnvironmentVariableW(L"LOCALAPPDATA", B, MAX_PATH);
			std::wstring Dir = std::wstring(B) + L"\\NeodymiumGame"; CreateDirectoryW(Dir.c_str(), nullptr);
			Dir += L"\\test"; CreateDirectoryW(Dir.c_str(), nullptr);
			return Dir + L"\\" + std::to_wstring(GetCurrentProcessId());
		}();
		return Value;
	}
	inline FILE*& Out() { static FILE* File = nullptr; return File; }

	inline std::string NameOf(const UObject* Obj) { auto S = Obj->Name.ToString(); return std::string(S.c_str()); }
	inline bool Is(const UObject* Obj) // a live entry of the object table (values read from memory may be anything)
	{
		// Asked of Windows rather than read directly: the server's crash reporter ends the process on the first bad read,
		// before any __except here can catch it (a match was lost that way).
		if (!Obj || (uint64(Obj) & 7) || uint64(Obj) < 0x10000 || uint64(Obj) >> 47) return false;
		uint8 Head[0x28]{}; SIZE_T Read = 0;
		if (!ReadProcessMemory(GetCurrentProcess(), Obj, Head, sizeof(Head), &Read) || Read != sizeof(Head)) return false;
		const int32 Index = ((const UObject*)Head)->Index;
		return Index >= 0 && Index < TUObjectArray::Num() && TUObjectArray::GetObjectByIndex(Index) == Obj && Obj->Class;
	}
	inline std::string PathOf(const UObject* Obj)
	{
		std::string Path = NameOf(Obj);
		for (auto Up = Obj->Outer; Is(Up); Up = Up->Outer) Path = NameOf(Up) + "." + Path;
		return Path;
	}
	inline bool Has(const std::string& Text, const std::string& Part) { return Part.empty() || Text.find(Part) != std::string::npos; }
	inline std::wstring Wide(const std::string& Text)
	{
		std::wstring W(size_t(MultiByteToWideChar(CP_UTF8, 0, Text.data(), int(Text.size()), nullptr, 0)), 0);
		MultiByteToWideChar(CP_UTF8, 0, Text.data(), int(Text.size()), W.data(), int(W.size())); return W;
	}

	template <typename F> inline void EachLive(const std::string& ClassPart, const std::string& NamePart, F&& Do)
	{
		const UClass* Class = ClassPart.empty() ? nullptr : FindClass(ClassPart.c_str());
		if (!ClassPart.empty() && !Class) { fprintf(Out(), "no class %s\n", ClassPart.c_str()); return; }
		for (int i = 0; i < TUObjectArray::Num(); i++)
		{
			auto Obj = TUObjectArray::GetObjectByIndex(i);
			if (!Obj || !Obj->Class || Obj->IsDefaultObject() || (Class && !Obj->IsA(Class))) continue;
			if (Has(NameOf(Obj), NamePart) && !Do((UObject*)Obj)) return;
		}
	}
	inline UObject* Find(const std::string& Text)
	{
		if (Text.empty()) return nullptr;
		if (Text[0] == '#') { auto Obj = (UObject*)TUObjectArray::GetObjectByIndex(atoi(Text.c_str() + 1)); return Is(Obj) ? Obj : nullptr; }
		if (Text[0] == '/') return (UObject*)FindObject(Wide(Text).c_str(), nullptr);
		if (Text == "pc" || Text == "pawn")
		{
			auto World = UWorld::GetWorld(); UObject* PC = nullptr;
			EachLive("PlayerController", "", [&](UObject* Obj) { if (Obj->GetOffset("Pawn") != uint32(-1)) PC = Obj; return !(PC && Is(GetFromOffset<UObject*>(PC, PC->GetOffset("Pawn")))); });
			return Text == "pc" || !PC ? PC : GetFromOffset<UObject*>(PC, PC->GetOffset("Pawn"));
		}
		const auto Colon = Text.find(':'); UObject* Found = nullptr;
		EachLive(Colon == std::string::npos ? "" : Text.substr(0, Colon), Colon == std::string::npos ? Text : Text.substr(Colon + 1), [&](UObject* Obj) { Found = Obj; return false; });
		return Found;
	}

	inline void Value(const uint8* At, uint32 Size)
	{
		const uint32 Shown = Size < 48 ? Size : 48;
		for (uint32 i = 0; i < Shown; i++) fprintf(Out(), "%02x", At[i]);
		if (Size == 4) fprintf(Out(), " (%d, %g)", *(int32*)At, *(float*)At);
		if (Size == 8 && Is(*(UObject**)At)) fprintf(Out(), " = %s #%d", NameOf(*(UObject**)At).c_str(), (*(UObject**)At)->Index);
	}
	inline std::vector<uint8> Parse(const std::string& Text)
	{
		std::vector<uint8> Bytes; const char Kind = Text.size() > 1 && Text[1] == ':' ? Text[0] : 0; const std::string Rest = Kind ? Text.substr(2) : Text;
		auto Put = [&](const void* At, size_t Size) { Bytes.insert(Bytes.end(), (const uint8*)At, (const uint8*)At + Size); };
		if (Kind == 'i') { int32 V = atoi(Rest.c_str()); Put(&V, 4); }
		else if (Kind == 'f') { float V = float(atof(Rest.c_str())); Put(&V, 4); }
		else if (Kind == 'b' || Kind == 'y') { uint8 V = uint8(atoi(Rest.c_str())); Put(&V, 1); }
		else if (Kind == 'n') { FName V(Wide(Rest).c_str()); Put(&V, sizeof(V)); }
		else if (Kind == 's') { auto Copy = new std::wstring(Wide(Rest)); struct { const wchar_t* D; int32 N, M; } V{ Copy->c_str(), int32(Copy->size() + 1), int32(Copy->size() + 1) }; Put(&V, 16); } // kept: the game may hold on to it
		else if (Kind == 'o') { UObject* V = Find(Rest); Put(&V, 8); }
		else if (Kind == 'v')
		{
			double V[3]{}; sscanf_s(Rest.c_str(), "%lf,%lf,%lf", &V[0], &V[1], &V[2]);
			for (double D : V) if (VersionInfo.FortniteVersion >= 20.00) Put(&D, 8); else { float S = float(D); Put(&S, 4); }
		}
		else if (Kind == 'h') for (size_t i = 0; i + 1 < Rest.size(); i += 2) { uint8 V = uint8(strtoul(Rest.substr(i, 2).c_str(), nullptr, 16)); Put(&V, 1); }
		return Bytes;
	}

	template <typename F> inline void EachField(const UStruct* Struct, bool Properties, F&& Do)
	{
		const bool New = VersionInfo.FortniteVersion >= 12.10; // properties left the object table
		for (; Is(Struct); Struct = Struct->GetSuper())
		{
			if (Properties && New) { for (auto P = Struct->GetChildProperties(); P; P = P->FField_GetNext()) Do(P, std::string(P->FField_GetName().ToSDKString().c_str())); }
			else for (auto P = Struct->GetChildren(); P; P = P->GetNext())
			{
				const bool Function = Is(P) && NameOf(P->Class) == "Function";
				if (Function != Properties) Do(P, std::string(P->GetName().ToSDKString().c_str()));
			}
		}
	}

	inline bool Visible(UObject* Widget) // on screen: a live widget (not a template inside an asset) with every parent visible
	{
		const UObject* Top = Widget; while (Is(Top->Outer)) Top = Top->Outer;
		if (NameOf(Top) != "/Engine/Transient") return false;
		auto Fn = Widget->GetFunction("IsVisible"); if (!Fn) return false;
		struct { bool V; uint8 Pad[15]; } P{}; Widget->ProcessEvent(Fn, &P); return P.V;
	}
	inline std::string TextOf(UObject* Block)
	{
		auto Get = Block->GetFunction("GetText"); auto Lib = (UObject*)DefaultObjImpl("KismetTextLibrary");
		auto Conv = Lib ? Lib->GetFunction("Conv_TextToString") : nullptr; if (!Get || !Conv) return "";
		alignas(16) uint8 P[64]{}; Block->ProcessEvent(Get, P);
		alignas(16) uint8 C[64]{}; auto Names = Conv->GetParamsNamed(); uint32 Ret = 0x18; for (auto& N : Names.NameOffsetMap) if (N.Name == "ReturnValue") Ret = N.Offset;
		memcpy(C, P, Ret); Lib->ProcessEvent(Conv, C);
		struct { wchar_t* D; int32 N, M; }& S = *(decltype(&S))(C + Ret); if (!S.D || S.N <= 1) return "";
		std::string T(size_t(WideCharToMultiByte(CP_UTF8, 0, S.D, S.N - 1, nullptr, 0, nullptr, nullptr)), 0); WideCharToMultiByte(CP_UTF8, 0, S.D, S.N - 1, T.data(), int(T.size()), nullptr, nullptr); return T;
	}

	inline void Call(UObject* Obj, const std::string& Name, const std::vector<std::string>& Args)
	{
		auto Fn = Obj->GetFunction(Name.c_str()); if (!Fn) { fprintf(Out(), "no function %s\n", Name.c_str()); return; }
		auto Params = Fn->GetParamsNamed(); std::vector<uint8> Mem(size_t(Params.Size) + 32); uint8* At = (uint8*)((uint64(Mem.data()) + 15) & ~15ull);
		size_t Next = 0;
		for (auto& P : Params.NameOffsetMap)
		{
			if (!(P.PropertyFlags & 0x80) || (P.PropertyFlags & 0x400) || Next >= Args.size()) continue; // inputs only, in order
			auto Bytes = Parse(Args[Next++]); memcpy(At + P.Offset, Bytes.data(), Bytes.size() < P.ElementSize ? Bytes.size() : P.ElementSize);
		}
		Obj->ProcessEvent(Fn, At);
		fprintf(Out(), "called %s.%s\n", NameOf(Obj).c_str(), Name.c_str());
		for (auto& P : Params.NameOffsetMap) if (P.PropertyFlags & 0x80) { fprintf(Out(), "  %s ", P.Name.c_str()); Value(At + P.Offset, P.ElementSize); fprintf(Out(), "\n"); }
	}

	inline void Run(const std::string& Line)
	{
		std::vector<std::string> P; for (size_t A = 0;;) { auto B = Line.find('|', A); P.push_back(Line.substr(A, B == std::string::npos ? B : B - A)); if (B == std::string::npos) break; A = B + 1; }
		const std::string Cmd = P[0]; const std::string First = P.size() > 1 ? P[1] : "", Second = P.size() > 2 ? P[2] : "", Third = P.size() > 3 ? P[3] : "";
		fprintf(Out(), "> %s\n", Line.c_str());
		if (Cmd == "world")
		{
			auto World = UWorld::GetWorld(); auto PC = Find("pc"), Pawn = Find("pawn");
			fprintf(Out(), "build %.2f world %s pc %s pawn %s\n", double(VersionInfo.FortniteVersion), Is((UObject*)World) ? NameOf((UObject*)World).c_str() : "-", PC ? NameOf(PC).c_str() : "-", Is(Pawn) ? NameOf(Pawn).c_str() : "-");
			auto Any = UObject::StaticClass()->GetDefaultObj(); const auto Game = uint64(GetModuleHandleW(nullptr));
			fprintf(Out(), "ProcessEvent slot %x at +%llx, name constructor +%llx, realloc +%llx\n", int(Offsets::ProcessEventVft), Any ? uint64(Any->Vft[Offsets::ProcessEventVft]) - Game : 0ull, uint64(Offsets::FNameConstructor) - Game, uint64(Offsets::Realloc) - Game);
			if (!Any)
			{
				auto C = FindClass("Class"); auto A = FindClass("Actor"); auto CD = C ? DefaultObjImpl(C, "Class") : nullptr; auto AD = A ? DefaultObjImpl(A, "Actor") : nullptr;
				fprintf(Out(), "no default objects: Class %p default %p, Actor %p default %p, Object %p, %d objects\n", C, CD, A, AD, FindClass("Object"), TUObjectArray::Num());
				for (int I = 0; I < TUObjectArray::Num(); ++I) if (auto Obj = TUObjectArray::GetObjectByIndex(I); Obj && (Obj->Class == C || Obj->Class == A) && I < 60000 && NameOf(Obj).find("efault__") != std::string::npos) fprintf(Out(), "  %d %s flags %x\n", I, NameOf(Obj).c_str(), int(Obj->ObjectFlags));
				return;
			}
			if (Is(Pawn)) Call(Pawn, "K2_GetActorLocation", {});
			return;
		}
		if (Cmd == "objects")
		{
			int Left = Third.empty() ? 60 : atoi(Third.c_str());
			EachLive(First, Second, [&](UObject* Obj) { fprintf(Out(), "#%d %s : %s\n", Obj->Index, PathOf(Obj).c_str(), NameOf(Obj->Class).c_str()); return --Left > 0; });
			return;
		}
		if (Cmd == "buttons" || Cmd == "click")
		{
			int Pressed = 0;
			EachLive(FindClass("CommonButtonBase") ? "CommonButtonBase" : "CommonButton", "", [&](UObject* Obj) {
				if (Cmd == "click" && !Has(NameOf(Obj), First)) return true;
				if (!Visible(Obj)) return true;
				fprintf(Out(), "#%d %s : %s\n", Obj->Index, NameOf(Obj).c_str(), NameOf(Obj->Class).c_str());
				if (Cmd == "click") { Call(Obj, "HandleButtonClicked", {}); ++Pressed; return false; }
				return true; });
			if (Cmd == "click") fprintf(Out(), "pressed %d\n", Pressed);
			return;
		}
		if (Cmd == "texts")
		{
			EachLive("TextBlock", First, [&](UObject* Obj) { if (Visible(Obj)) { auto T = TextOf(Obj); if (!T.empty()) fprintf(Out(), "#%d %s: %s\n", Obj->Index, NameOf(Obj).c_str(), T.c_str()); } return true; });
			return;
		}
		if (Cmd == "key") // key|virtual key code|1 down, 0 up : sent to this game's own window (1 = left, 2 = right mouse button)
		{
			struct Search { HWND Window; } Own{};
			EnumWindows([](HWND Window, LPARAM Arg) -> BOOL { DWORD Pid = 0; GetWindowThreadProcessId(Window, &Pid); wchar_t Class[32]{}; GetClassNameW(Window, Class, 32);
				if (Pid != GetCurrentProcessId() || wcscmp(Class, L"UnrealWindow") || !IsWindowVisible(Window)) return TRUE;
				((Search*)Arg)->Window = Window; return FALSE; }, (LPARAM)&Own);
			const int Key = atoi(First.c_str()); const bool Down = Second != "0"; RECT Box{}; if (Own.Window) GetClientRect(Own.Window, &Box);
			const LPARAM Middle = MAKELPARAM(Box.right / 2, Box.bottom / 2), Scan = LPARAM(MapVirtualKeyW(Key, MAPVK_VK_TO_VSC)) << 16;
			const bool Sent = Own.Window && (Key == 1 ? PostMessageW(Own.Window, Down ? WM_LBUTTONDOWN : WM_LBUTTONUP, Down ? MK_LBUTTON : 0, Middle)
				: Key == 2 ? PostMessageW(Own.Window, Down ? WM_RBUTTONDOWN : WM_RBUTTONUP, Down ? MK_RBUTTON : 0, Middle)
				: PostMessageW(Own.Window, Down ? WM_KEYDOWN : WM_KEYUP, Key, Scan | (Down ? 1 : LPARAM(0xC0000001))));
			fprintf(Out(), Sent ? "sent\n" : "no game window\n"); return;
		}
		if (Cmd == "console") { UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(Wide(First).c_str()), nullptr); fprintf(Out(), "sent\n"); return; }

		auto Obj = Find(First); if (!Obj) { fprintf(Out(), "no object %s\n", First.c_str()); return; }
		fprintf(Out(), "#%d %s : %s\n", Obj->Index, PathOf(Obj).c_str(), NameOf(Obj->Class).c_str());
		const UStruct* Struct = (const UStruct*)Obj->Class;
		if (Cmd == "list") // the elements of an array property, with the name each one starts with
		{
			EachField(Struct, true, [&](const UField* Field, const std::string& Name) {
				if (Name != Second) return;
				auto& Items = *(TArray<uint8>*)((uint8*)Obj + GetFromOffset<uint32>(Field, Offsets::Offset_Internal));
				const int Step = P.size() > 3 ? atoi(P[3].c_str()) : 8;
				for (int I = 0; I < Items.Num() && I < 64; I++)
				{
					auto At = (uint8*)Items.GetData() + int64(I) * Step;
					fprintf(Out(), "  [%d] ", I); Value(At, Step); if (*(uint32*)At < 0x4000000 && *(uint32*)(At + 4) < 0x10000) fprintf(Out(), " %s", ((FName*)At)->ToString().c_str());
					for (int O = 0; O + 4 <= Step && O < 48; O += 4) fprintf(Out(), " %g", *(float*)(At + O));
					fprintf(Out(), "\n");
				} });
			return;
		}
		if (Cmd == "props" || Cmd == "get" || Cmd == "set")
			EachField(Struct, true, [&](const UField* Field, const std::string& Name) {
				if (Cmd == "props" ? !Has(Name, Second) : Name != Second) return;
				const uint32 Offset = GetFromOffset<uint32>(Field, Offsets::Offset_Internal), Size = GetFromOffset<uint32>(Field, Offsets::ElementSize);
				if (Cmd == "set") { auto Bytes = Parse(Third); memcpy((uint8*)Obj + Offset, Bytes.data(), Bytes.size() < Size ? Bytes.size() : Size); }
				fprintf(Out(), "  %s @%x size %u ", Name.c_str(), Offset, Size); Value((uint8*)Obj + Offset, Size); fprintf(Out(), "\n"); });
		else if (Cmd == "fields") // of a struct or class object itself; flag 20 = replicated
			EachField((const UStruct*)Obj, true, [&](const UField* Field, const std::string& Name) {
				if (Has(Name, Second)) fprintf(Out(), "  %s @%x size %u flags %llx\n", Name.c_str(), GetFromOffset<uint32>(Field, Offsets::Offset_Internal), GetFromOffset<uint32>(Field, Offsets::ElementSize), GetFromOffset<uint64>(Field, Offsets::PropertyFlags)); });
		else if (Cmd == "funcs") EachField(Struct, false, [&](const UField*, const std::string& Name) { if (Has(Name, Second)) fprintf(Out(), "  %s\n", Name.c_str()); });
		else if (Cmd == "call") Call(Obj, Second, P.size() > 3 ? std::vector<std::string>(P.begin() + 3, P.end()) : std::vector<std::string>{});
		else fprintf(Out(), "unknown command\n");
	}
	inline void RunSafe(const std::string* Line) { __try { Run(*Line); } __except (EXCEPTION_EXECUTE_HANDLER) { fprintf(Out(), "failed: exception 0x%lx\n", GetExceptionCode()); } }

	// Game thread, as often as convenient.
	inline void Tick()
	{
		if (!On()) return;
		static ULONGLONG Next = 0; if (GetTickCount64() < Next) return; Next = GetTickCount64() + 50;
		const std::wstring In = FileBase() + L".cmd";
		if (GetFileAttributesW(In.c_str()) == INVALID_FILE_ATTRIBUTES) return;
		std::string Text; FILE* File = nullptr;
		if (_wfopen_s(&File, In.c_str(), L"rb") != 0 || !File) return; // still being written
		char B[4096]; for (size_t N; (N = fread(B, 1, sizeof(B), File)) > 0;) Text.append(B, N); fclose(File); DeleteFileW(In.c_str());
		if (_wfopen_s(&Out(), (FileBase() + L".tmp").c_str(), L"wb") != 0 || !Out()) return;
		for (size_t A = 0; A < Text.size();)
		{
			auto E = Text.find('\n', A); if (E == std::string::npos) E = Text.size();
			std::string Line = Text.substr(A, E - A); while (!Line.empty() && Line.back() == '\r') Line.pop_back(); A = E + 1;
			if (!Line.empty()) RunSafe(&Line);
		}
		fprintf(Out(), "== done\n"); fclose(Out()); Out() = nullptr;
		MoveFileExW((FileBase() + L".tmp").c_str(), (FileBase() + L".out").c_str(), MOVEFILE_REPLACE_EXISTING);
	}
}

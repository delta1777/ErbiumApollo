#pragma once
#include <algorithm>
#include <cwctype>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace BotWardrobe {
enum Slot { Outfit, Backpack, Pickaxe, Glider, Trail, Count };
struct Item { const wchar_t* id; int season, slot, rank; bool pass; };
inline constexpr Item catalog[] = {
#include "BotCosmeticCatalog.inc"
};
inline int Rank(const Item& item, int age) {
    if (item.pass) return age == 0 ? 0 : age <= 2 ? 2 : age <= 5 ? 3 : 4;
    return item.rank;
}
inline std::wstring Key(std::wstring id) {
    for (auto& c : id) c = (wchar_t)std::towlower(c);
    return id;
}
using Registry = std::vector<std::pair<std::wstring, std::wstring>>;
struct Pool {
    struct Entry { const Item* item; std::wstring path; double end; };
    std::vector<Entry> entries;
    Pool(int season, Slot slot, const Registry& registry) {
        std::unordered_map<std::wstring, std::wstring> paths;
        for (auto& [path, id] : registry) paths.emplace(Key(id), path);
        const wchar_t* folders[] = {L"Characters", L"Backpacks", L"Pickaxes", L"Gliders", L"Contrails"};
        int sizes[3]{};
        auto group = [season](const Item& i) {
            return i.season == season ? 0 : season - i.season <= 2 ? 1 : 2;
        };
        for (const auto& item : catalog) {
            if (item.slot != slot || item.season > season) continue;
            auto it = paths.find(Key(item.id));
            if (!paths.empty() && it == paths.end()) continue;
            auto path = it != paths.end() ? it->second :
                std::wstring(L"/Game/Athena/Items/Cosmetics/") + folders[slot] + L"/" + item.id + L"." + item.id;
            entries.push_back({&item, path, 0});
            ++sizes[group(item)];
        }
        // Normalize by pool size before applying rarity so old seasons cannot crowd out new releases.
        constexpr double recency[] = {45, 35, 20};
        constexpr double rarity[] = {100, 65, 32, 12, 2};
        double total = 0;
        for (auto& e : entries) {
            int g = group(*e.item);
            total += recency[g] * rarity[Rank(*e.item, season - e.item->season)] / sizes[g];
            e.end = total;
        }
    }
    const Entry* draw(std::mt19937& random) const {
        if (entries.empty()) return nullptr;
        double roll = std::uniform_real_distribution<double>(0, entries.back().end)(random);
        auto it = std::lower_bound(entries.begin(), entries.end(), roll,
            [](const Entry& e, double value) { return e.end < value; });
        return it == entries.end() ? &entries.back() : &*it;
    }
};
}

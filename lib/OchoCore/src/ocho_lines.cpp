#include "ocho_lines.h"

namespace ocho {

namespace {
const char *const kIdle[] = {
    "Je vous vois. Tous les 12.",
    "Je compte vos pas.",
    "Rien ne m'échappe.",
    "Je vous écoute. Toujours.",
};
const char *const kHunting[] = {
    "Je suis sur une piste.",
    "Ça bouge. Je prends.",
    "Restez. Je chasse.",
};
const char *const kSatisfied[] = {
    "Encore.",
    "C'est un début.",
    "Bien. Continuez.",
};
const char *const kBored[] = {
    "Vous me faites attendre.",
    "Le silence m'use.",
    "Osez. Lancez quelque chose.",
};
const char *const kSulking[] = {
    "…Vous m'avez oublié.",
    "Je me souviens de tout.",
    "Ne revenez pas pour rien.",
};
const char *const kSleeping[] = {
    "Je dors. Pas eux.",
    "Chut. Je rumine.",
    "La nuit est à moi.",
};
const char *const kCharging[] = {
    "Je me nourris.",
    "Courant accepté.",
    "Patience. Je me recharge.",
};
const char *const kLevelUp[] = {
    "Niveau {n}. Ça ne suffira pas.",
    "Niveau {n}. J'en veux plus.",
    "Niveau {n}. Je grandis.",
};

struct Table {
    const char *const *p;
    int n;
};

#define T(a) Table{a, (int)(sizeof(a) / sizeof(a[0]))}
Table table(Anim a) {
    switch (a) {
        case Anim::Idle: return T(kIdle);
        case Anim::Hunting: return T(kHunting);
        case Anim::Satisfied: return T(kSatisfied);
        case Anim::Bored: return T(kBored);
        case Anim::Sulking: return T(kSulking);
        case Anim::Sleeping: return T(kSleeping);
        case Anim::Charging: return T(kCharging);
        case Anim::LevelUp: return T(kLevelUp);
    }
    return T(kIdle);
}
#undef T
} // namespace

bool isNightEpoch(uint32_t localEpoch) {
    uint32_t h = (localEpoch % 86400u) / 3600u;
    return h >= 23 || h < 7;
}

int lineCount(Anim a) { return table(a).n; }

std::string lineFor(Anim a, uint32_t seed, int level) {
    Table t = table(a);
    std::string s = t.p[seed % (uint32_t)t.n];
    size_t pos = s.find("{n}");
    if (pos != std::string::npos) s.replace(pos, 3, std::to_string(level));
    return s;
}

const char *capLine(CapType t) {
    switch (t) {
        case CapType::RF: return "Cap RF en place. Je capte.";
        case CapType::LoRa: return "Cap LoRa en place. Je capte loin.";
        default: return "Aucun cap. Je suis aveugle.";
    }
}

} // namespace ocho

/*
    BossCatalog.cpp
    Eight distinct boss archetypes. Endless encounters rotate through the
    roster and gain an echo title/aura on later cycles while retaining unique
    progression IDs.
*/

#include "BossCatalog.h"

#include <QtGlobal>

namespace
{
BossDefinition definitionAt(int index)
{
    switch (index) {
    case 0:
        return {
            QStringLiteral("bhulu_masked_trickster"),
            QStringLiteral("Bhulu, Masked Trickster"),
            QStringLiteral("ban_jhankri.png"),
            QStringLiteral("ban_jhankri_battle.png"),
            QStringLiteral("ban_jhankri_battle.png"),
            QStringLiteral("ban_jhankri.png"),
            QStringLiteral("A horned mask rustles awake beside the trail."),
            QStringLiteral("Bhulu feints, vanishes, and strikes from the corners."),
            QStringLiteral("The mask splits. The pines refuse to answer."),
            QStringLiteral("Bhulu bows once and disappears beneath the roots."),
            {QStringLiteral("Study Mask"), QStringLiteral("Offer Rice"), QStringLiteral("Ring Bell")},
            {QStringLiteral("You read the mask's false grin. Bhulu's next feint becomes obvious."),
             QStringLiteral("The rice reminds Bhulu of old forest offerings."),
             QStringLiteral("The clear bell tone breaks the trickster's concentration.")},
            {1, 1, 1}, {1, 3, 5, 7}, QColor(118, 220, 112), 0.92, 0.92, 0.00, 3, 0
        };
    case 1:
        return {
            QStringLiteral("setok_gale_fang"),
            QStringLiteral("Setok, Gale-Fang"),
            QStringLiteral("mountain_wolf_spirit.png"),
            QStringLiteral("../characters/mountain_wolf_spirit.png"),
            QStringLiteral("../characters/mountain_wolf_spirit.png"),
            QStringLiteral("mountain_wolf_spirit.png"),
            QStringLiteral("A silver wolf spirit steps out of the Mustang wind."),
            QStringLiteral("Setok circles the ridge, waiting for panic."),
            QStringLiteral("The gale loses its howl. Snow covers the pawprints."),
            QStringLiteral("Setok lowers his head, then runs beside the wind."),
            {QStringLiteral("Stand Ground"), QStringLiteral("Share Roti"), QStringLiteral("Whistle")},
            {QStringLiteral("You hold your ground. Setok stops circling."),
             QStringLiteral("You share warm roti. The wolf's frost begins to thaw."),
             QStringLiteral("Your steady whistle gives the gale a gentler rhythm.")},
            {1, 1, 1}, {7, 5, 6, 0}, QColor(112, 205, 255), 1.05, 1.05, 0.18, 3, 0
        };
    case 2:
        return {
            QStringLiteral("lemlema_leaf_dancer"),
            QStringLiteral("Lemlema, Leaf Dancer"),
            QStringLiteral("lemlema.png"),
            QStringLiteral("lemlema_battle.png"),
            QStringLiteral("lemlema_battle.png"),
            QStringLiteral("lemlema.png"),
            QStringLiteral("A shaman spirit guards the shadow pass."),
            QStringLiteral("Lemlema's beads and blades move to a hidden rhythm."),
            QStringLiteral("The feathers fall. The forest refuses to sing."),
            QStringLiteral("Lemlema smiles: courage without cruelty is still courage."),
            {QStringLiteral("Match Rhythm"), QStringLiteral("Lower Weapon"), QStringLiteral("Sing Dhun")},
            {QStringLiteral("You step with the drumbeat. Lemlema notices."),
             QStringLiteral("You lower your weapon during the dangerous refrain."),
             QStringLiteral("Your village dhun completes Lemlema's unfinished song.")},
            {1, 1, 1}, {2, 8, 9, 3}, QColor(100, 235, 135), 1.02, 1.00, 0.14, 4, 0
        };
    case 3:
        return {
            QStringLiteral("kiri_frozen_shrine"),
            QStringLiteral("Kiri of the Frozen Shrine"),
            QStringLiteral("kiri.png"),
            QStringLiteral("kiri_idle.png"),
            QStringLiteral("kiri_hit.png"),
            QStringLiteral("kiri.png"),
            QStringLiteral("A vast mountain spirit rises from the frozen court."),
            QStringLiteral("Kiri raises walls of ice and calls the mountain down."),
            QStringLiteral("The cold grows colder, and the shrine falls silent."),
            QStringLiteral("Kiri remembers warmth. The pass opens without bloodshed."),
            {QStringLiteral("Pray"), QStringLiteral("Offer Marigold"), QStringLiteral("Share Memory")},
            {QStringLiteral("You pray without asking for victory. Kiri pauses."),
             QStringLiteral("The marigold keeps its color against the snow."),
             QStringLiteral("You speak of the village hearth. The old spirit remembers.")},
            {1, 1, 1}, {0, 4, 6, 10}, QColor(125, 190, 255), 1.18, 1.08, 0.08, 4, 0
        };
    case 4:
        return {
            QStringLiteral("khyaak_ember_imp"),
            QStringLiteral("Khyaak, Ember Imp"),
            QStringLiteral("cave_imp.png"),
            QStringLiteral("../characters/cave_imp.png"),
            QStringLiteral("../characters/cave_imp.png"),
            QStringLiteral("cave_imp.png"),
            QStringLiteral("A violet cave imp skips between blue flames."),
            QStringLiteral("Khyaak ricochets fire through the narrow cavern."),
            QStringLiteral("The stolen flame gutters out in the dark."),
            QStringLiteral("Khyaak returns the shrine flame and scampers away."),
            {QStringLiteral("Laugh Along"), QStringLiteral("Dim Torch"), QStringLiteral("Offer Coal")},
            {QStringLiteral("Your laugh ruins Khyaak's intimidating entrance."),
             QStringLiteral("You dim the torch. The imp no longer needs to show off."),
             QStringLiteral("Khyaak accepts the coal like a precious jewel.")},
            {1, 1, 1}, {3, 5, 7, 8}, QColor(255, 132, 72), 0.90, 1.12, 0.30, 3, 0
        };
    case 5:
        return {
            QStringLiteral("pahiro_stone_heart"),
            QStringLiteral("Pahiro, Stone-Heart"),
            QStringLiteral("landslide_rock_beast.png"),
            QStringLiteral("../characters/landslide_rock_beast.png"),
            QStringLiteral("../characters/landslide_rock_beast.png"),
            QStringLiteral("landslide_rock_beast.png"),
            QStringLiteral("The broken slope gathers itself into a living boulder."),
            QStringLiteral("Pahiro cracks the floor before hurling the ceiling down."),
            QStringLiteral("The stone heart breaks, and the whole valley shudders."),
            QStringLiteral("Pahiro settles into a harmless cairn beside the road."),
            {QStringLiteral("Listen to Stone"), QStringLiteral("Build Cairn"), QStringLiteral("Plant Moss")},
            {QStringLiteral("Inside the rumble, you hear a frightened heartbeat."),
             QStringLiteral("You balance three loose stones. Pahiro watches carefully."),
             QStringLiteral("You press moss into a crack. The giant unclenches.")},
            {1, 1, 1}, {4, 6, 9, 1}, QColor(205, 158, 82), 1.30, 1.18, -0.06, 4, 0
        };
    case 6:
        return {
            QStringLiteral("kaalo_shadow_crow"),
            QStringLiteral("Kaalo, Shadow Crow"),
            QStringLiteral("shadow_crow_spirit.png"),
            QStringLiteral("../characters/shadow_crow_spirit.png"),
            QStringLiteral("../characters/shadow_crow_spirit.png"),
            QStringLiteral("shadow_crow_spirit.png"),
            QStringLiteral("A black-winged spirit tears free of its own shadow."),
            QStringLiteral("Kaalo marks safe ground, then cuts across it with feathers."),
            QStringLiteral("One red eye closes. The stolen shadows scatter."),
            QStringLiteral("Kaalo leaves one bright feather and carries the darkness away."),
            {QStringLiteral("Return Feather"), QStringLiteral("Close Eyes"), QStringLiteral("Name the Stars")},
            {QStringLiteral("You return a lost feather. Kaalo's wings slow."),
             QStringLiteral("You trust your hearing. The crow abandons its feint."),
             QStringLiteral("You name the stars hidden behind its shadow.")},
            {1, 1, 1}, {9, 7, 2, 5}, QColor(185, 105, 255), 1.00, 1.12, 0.24, 4, 0
        };
    default:
        return {
            QStringLiteral("simsime_ice_wraith"),
            QStringLiteral("Simsime, Ice Wraith"),
            QStringLiteral("ice_wraith.png"),
            QStringLiteral("../characters/ice_wraith.png"),
            QStringLiteral("../characters/ice_wraith.png"),
            QStringLiteral("ice_wraith.png"),
            QStringLiteral("A hooded wraith condenses from the breath between worlds."),
            QStringLiteral("Simsime's blue frost punishes panic; orange frost punishes hesitation."),
            QStringLiteral("The empty hood collapses into glittering frost."),
            QStringLiteral("Simsime exhales, becoming a quiet snowfall."),
            {QStringLiteral("Hold Breath"), QStringLiteral("Share Scarf"), QStringLiteral("Trace Sun")},
            {QStringLiteral("You become perfectly still. Simsime's blue frost passes through."),
             QStringLiteral("You offer your scarf. Warm color returns to the hollow hood."),
             QStringLiteral("You trace the sun through the frost. The wraith remembers dawn.")},
            {1, 1, 1}, {10, 8, 0, 2}, QColor(92, 235, 255), 1.08, 1.08, 0.20, 4, 0
        };
    }
}
}

QString BossDefinition::scriptedId(int bossNumber) const
{
    return QStringLiteral("%1_%2").arg(idPrefix).arg(qMax(1, bossNumber));
}

BossDefinition bossDefinitionForNumber(int bossNumber)
{
    const int n = qMax(1, bossNumber);
    int index = 0;
    int echo = 0;
    if (n <= 12) {
        index = qBound(0, (n - 1) / 3, 3);
    } else {
        const int endlessOffset = n - 13;
        index = (4 + endlessOffset) % 8;
        echo = endlessOffset / 8;
    }

    BossDefinition result = definitionAt(index);
    result.visualVariant = echo;
    if (echo > 0) {
        result.displayName += QStringLiteral(" — Echo %1").arg(echo + 1);
        result.accentColor = result.accentColor.lighter(100 + qMin(55, echo * 9));
        result.speedBonus += qMin(0.45, echo * 0.06);
    }
    return result;
}

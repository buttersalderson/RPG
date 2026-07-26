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
int archetypeIndexForNumber(int bossNumber)
{
    const int n = qMax(1, bossNumber);
    if (n <= 12) return qBound(0, (n - 1) / 3, 3);
    return (4 + n - 13) % 8;
}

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
    int echo = 0;
    const int index = archetypeIndexForNumber(n);
    if (n >= 13) echo = (n - 13) / 8;

    BossDefinition result = definitionAt(index);
    result.visualVariant = echo;
    if (echo > 0) {
        result.displayName += QStringLiteral(" — Echo %1").arg(echo + 1);
        result.accentColor = result.accentColor.lighter(100 + qMin(55, echo * 9));
        result.speedBonus += qMin(0.45, echo * 0.06);
    }
    return result;
}

QStringList bossPreludeForNumber(int bossNumber)
{
    switch (archetypeIndexForNumber(bossNumber)) {
    case 0:
        return {
            QStringLiteral("Before Dorje Bell Village had a name, travelers left rice beneath these pines so the forest would guide them home."),
            QStringLiteral("When the Long Monsoon washed the offerings away, Bhulu kept the abandoned promise and wore its loneliness as a smiling mask."),
            QStringLiteral("Now the trickster demands proof that people remember more than fear.")
        };
    case 1:
        return {
            QStringLiteral("Setok once ran beside the salt caravans, carrying lost voices through passes no human could cross alone."),
            QStringLiteral("The Long Monsoon buried the old cairns, and every unanswered rescue call sharpened the spirit's grief into a gale."),
            QStringLiteral("He circles you now, waiting to learn whether you will stand with the stranded or save only yourself.")
        };
    case 2:
        return {
            QStringLiteral("Lemlema taught the Crowroot clans a song whose rhythm kept people together when the forest paths disappeared."),
            QStringLiteral("Generations repeated the melody but forgot its final vow: no voice survives by drowning out another."),
            QStringLiteral("The Leaf Dancer raises bead and blade, asking whether you can listen while danger is still moving.")
        };
    case 3:
        return {
            QStringLiteral("Kiri rang the first Memory Bell when the mountain villages promised to share fire through every winter."),
            QStringLiteral("As those promises weakened, the guardian accepted the Long Monsoon's trial and sealed the summit beneath ice."),
            QStringLiteral("Four restored vows echo behind you. Kiri will now judge what your victories have taught them to mean.")
        };
    case 4:
        return {
            QStringLiteral("Khyaak was once entrusted with carrying a single shrine flame between worlds."),
            QStringLiteral("Nobody returned to claim it, so the imp fed the flame with jokes, stolen coal, and a century of pretending not to care."),
            QStringLiteral("The ember flares as you approach. Khyaak would rather burn the road than be abandoned again.")
        };
    case 5:
        return {
            QStringLiteral("Pahiro formed from the stones of a pilgrim road left unrepaired after a landslide."),
            QStringLiteral("Every traveler stepped around the ruin until the forgotten road learned to mistake neglect for hatred."),
            QStringLiteral("A stone heart beats beneath the rubble, terrified that rebuilding is only another word for breaking.")
        };
    case 6:
        return {
            QStringLiteral("Kaalo gathered the shadows cast by every promise people made and quietly refused to keep."),
            QStringLiteral("The crow carried that darkness so villages could wake without remembering their shame."),
            QStringLiteral("Now the burden has grown heavier than its wings, and Kaalo tests whether you will reclaim even one shadow.")
        };
    default:
        return {
            QStringLiteral("Simsime was the first winter breath to cross the veil when the Spirit Realm opened."),
            QStringLiteral("It watched generations hurry through grief or freeze inside it, never learning when to move and when to remain still."),
            QStringLiteral("The wraith draws one final breath. Your answer must be given through patience, motion, and choice.")
        };
    }
}

QStringList bossEpilogueForNumber(int bossNumber, bool spared)
{
    const int index = archetypeIndexForNumber(bossNumber);
    if (spared) {
        switch (index) {
        case 0:
            return {
                QStringLiteral("Bhulu lifts the smiling mask. Beneath it is not a monster, but the tired face of a guide who waited too long."),
                QStringLiteral("The trickster returns the first bell-note and leaves a bowl of rice beneath the oldest pine.")
            };
        case 1:
            return {
                QStringLiteral("Setok stops circling and listens as the restored cairns answer one another across the ridge."),
                QStringLiteral("The wolf spirit runs ahead, carrying news of an open pass to every traveler still sheltering below.")
            };
        case 2:
            return {
                QStringLiteral("Lemlema lowers every blade and invites your heartbeat into the missing final measure."),
                QStringLiteral("The completed Crowroot song spreads through the forest, and paths hidden for years begin to remember their names.")
            };
        case 3:
            return {
                QStringLiteral("Kiri places one enormous hand over the Memory Bell and hears all four restored vows ringing together."),
                QStringLiteral("The summit storm becomes gentle snow. The guardian opens the Spirit Realm as an ally rather than a jailer.")
            };
        case 4:
            return {
                QStringLiteral("Khyaak admits the stolen flame was never stolen; it was simply forgotten."),
                QStringLiteral("The imp returns it to the shrine, then keeps one harmless spark as proof that someone finally came back.")
            };
        case 5:
            return {
                QStringLiteral("You rebuild a small cairn instead of striking the exposed stone heart."),
                QStringLiteral("Pahiro settles beside the Echo Route, becoming a landmark that will guide rather than obstruct future travelers.")
            };
        case 6:
            return {
                QStringLiteral("You accept the bright feather and name one promise you still intend to keep."),
                QStringLiteral("Kaalo releases the stolen shadows. Dawn reaches the road without asking the crow to carry its darkness alone.")
            };
        default:
            return {
                QStringLiteral("You wait through the cold until Simsime no longer mistakes stillness for surrender."),
                QStringLiteral("The empty hood exhales into quiet snowfall, leaving a warm scarf folded beside the open path.")
            };
        }
    }

    switch (index) {
    case 0:
        return {
            QStringLiteral("Bhulu's mask splits before the face beneath it can be seen."),
            QStringLiteral("The first bell-note escapes through the crack, but the pines keep the trickster's unanswered story.")
        };
    case 1:
        return {
            QStringLiteral("Setok's gale collapses into a silence deeper than snow."),
            QStringLiteral("The pass opens, though distant travelers will never know who once carried their voices home.")
        };
    case 2:
        return {
            QStringLiteral("Lemlema's beads scatter, each one sounding a fragment of the unfinished song."),
            QStringLiteral("The forest reveals its road, but the missing final vow can no longer be taught—only guessed.")
        };
    case 3:
        return {
            QStringLiteral("Kiri falls beside the Memory Bell, and a final fracture runs through its restored bronze."),
            QStringLiteral("The storm ends by force. The Spirit Realm opens beneath a sky that remembers exactly how you arrived.")
        };
    case 4:
        return {
            QStringLiteral("The shrine flame gutters as Khyaak disappears into its own smoke."),
            QStringLiteral("You recover the ember, but it no longer laughs when the dark closes around it.")
        };
    case 5:
        return {
            QStringLiteral("Pahiro breaks apart, opening the road beneath a rain of silent stones."),
            QStringLiteral("No cairn marks what happened here; future travelers will only wonder why the mountain feels afraid.")
        };
    case 6:
        return {
            QStringLiteral("Kaalo's red eye closes, and every stolen shadow rushes home at once."),
            QStringLiteral("The road brightens, but the people beyond the veil wake carrying burdens they no longer know how to name.")
        };
    default:
        return {
            QStringLiteral("Simsime's hood collapses before the last breath can escape."),
            QStringLiteral("The frost clears from the road, leaving no witness to explain why the dawn feels colder.")
        };
    }
}

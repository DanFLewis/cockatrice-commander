// ChooseType and ChooseColor: the support side. The resolve side is game/effects/choose_handler.cpp in the network
// library. The player picks one value from a closed list through the prompt protocol and the value is stored on the
// source permanent (ServerInfo_Card.chosen), where statics read it as `ChosenType`. Random choices, secret choices, a
// choice made by another player and types read from a zone stay manual.

#include "../choose_spec.h"
#include "../effect_registry.h"

namespace rules
{

namespace
{

const QStringList kCardTypes = {"Artifact", "Battle",   "Creature", "Enchantment", "Instant",
                                "Kindred",  "Land",     "Planeswalker", "Sorcery"};
const QStringList kBasicLandTypes = {"Plains", "Island", "Swamp", "Mountain", "Forest"};
const QStringList kColors = {"White", "Blue", "Black", "Red", "Green"};

QStringList splitList(const QString &text)
{
    QStringList list;
    for (const QString &part : text.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        list.append(part.trimmed());
    }
    return list;
}

QString capitalised(QString word)
{
    word = word.trimmed();
    return word.isEmpty() ? word : word.left(1).toUpper() + word.mid(1).toLower();
}

} // namespace

const QStringList &ChooseSpec::creatureTypes()
{
    static const QStringList types = QString(
        "Advisor,Aetherborn,Alien,Ally,Angel,Antelope,Ape,Archer,Archon,Armadillo,Army,Artificer,Assassin,Assembly-Worker,"
        "Astartes,Atog,Aurochs,Avatar,Azra,Badger,Balloon,Barbarian,Bard,Basilisk,Bat,Bear,Beast,Beaver,Beeble,Beholder,"
        "Berserker,Bird,Bison,Blinkmoth,Boar,Bringer,Brushwagg,Camarid,Camel,Capybara,Caribou,Carrier,Cat,Centaur,Chimera,"
        "Citizen,Cleric,Clown,Cockatrice,Construct,Coward,Coyote,Crab,Crocodile,Cyclops,Dauthi,Demigod,Demon,Deserter,"
        "Detective,Devil,Dinosaur,Djinn,Dog,Dragon,Drake,Dreadnought,Drone,Druid,Dryad,Dwarf,Efreet,Egg,Elder,Eldrazi,"
        "Elemental,Elephant,Elf,Elk,Employee,Eye,Faerie,Ferret,Fish,Flagbearer,Fox,Fractal,Frog,Fungus,Gamer,Gargoyle,"
        "Germ,Giant,Gith,Gnoll,Gnome,Goat,Goblin,God,Golem,Gorgon,Graveborn,Gremlin,Griffin,Guest,Hag,Halfling,Hamster,"
        "Harpy,Hellion,Hippo,Hippogriff,Homarid,Homunculus,Horror,Horse,Human,Hydra,Hyena,Illusion,Imp,Incarnation,Inkling,"
        "Insect,Jackal,Jellyfish,Juggernaut,Kavu,Kirin,Kithkin,Knight,Kobold,Kor,Kraken,Llama,Lamia,Lammasu,Leech,Leviathan,"
        "Lhurgoyf,Licid,Lizard,Manticore,Masticore,Mercenary,Merfolk,Metathran,Minion,Minotaur,Mite,Mole,Monger,Mongoose,"
        "Monk,Monkey,Moonfolk,Mount,Mouse,Mutant,Myr,Mystic,Naga,Nautilus,Nephilim,Nightmare,Nightstalker,Ninja,Noble,Noggle,"
        "Nomad,Nymph,Octopus,Ogre,Ooze,Orb,Orc,Orgg,Otter,Ouphe,Ox,Oyster,Pangolin,Peasant,Pegasus,Pentavite,Performer,Pest,"
        "Phelddagrif,Phoenix,Phyrexian,Pilot,Pincher,Pirate,Plant,Porcupine,Possum,Praetor,Primarch,Prism,Processor,Rabbit,"
        "Raccoon,Ranger,Rat,Rebel,Reflection,Rhino,Rigger,Robot,Rogue,Sable,Salamander,Samurai,Sand,Saproling,Satyr,Scarecrow,"
        "Scientist,Scion,Scorpion,Scout,Sculpture,Serf,Serpent,Servo,Shade,Shaman,Shapeshifter,Shark,Sheep,Siren,Skeleton,"
        "Skunk,Slith,Sliver,Sloth,Slug,Snail,Snake,Soldier,Soltari,Spawn,Specter,Spellshaper,Sphinx,Spider,Spike,Spirit,"
        "Splinter,Sponge,Squid,Squirrel,Starfish,Surrakar,Survivor,Tentacle,Tetravite,Thalakos,Thopter,Thrull,Tiefling,Treefolk,"
        "Trilobite,Triskelavite,Troll,Turtle,Tyranid,Unicorn,Vampire,Vedalken,Viashino,Volver,Wall,Walrus,Warlock,Warrior,"
        "Weasel,Weird,Werewolf,Whale,Wizard,Wolf,Wolverine,Wombat,Worm,Wraith,Wurm,Yeti,Zombie,Zubera")
                                         .split(QLatin1Char(','));
    return types;
}

ChooseSpec ChooseSpec::parse(const ScriptAbility &link)
{
    ChooseSpec spec;
    if (link.api == QLatin1String("ChooseColor")) {
        spec.kind = Color;
        spec.options = kColors;
        if (link.has(QStringLiteral("Random")) || link.has(QStringLiteral("TwoColors")) ||
            link.has(QStringLiteral("OrColors")) || link.has(QStringLiteral("ColorsFrom")) ||
            link.has(QStringLiteral("ExcludeColorsFrom")) || link.has(QStringLiteral("Choices")) ||
            link.has(QStringLiteral("UpTo"))) {
            spec.reasons.append(QStringLiteral("choose:color-shape"));
        }
        for (const QString &excluded : splitList(link.param(QStringLiteral("Exclude")))) {
            spec.options.removeAll(capitalised(excluded));
        }
    } else {
        spec.kind = Type;
        const QString type = link.param(QStringLiteral("Type")).trimmed();
        if (link.has(QStringLiteral("AtRandom")) || link.has(QStringLiteral("Secretly")) ||
            link.has(QStringLiteral("MostPrevalentInDefinedZone")) || link.has(QStringLiteral("TypesFromDefined")) ||
            link.has(QStringLiteral("ChooseType2")) || link.has(QStringLiteral("ChooseNoted"))) {
            spec.reasons.append(QStringLiteral("choose:type-shape"));
        }
        if (type == QLatin1String("Creature")) {
            spec.options = creatureTypes();
        } else if (type == QLatin1String("Card")) {
            spec.options = kCardTypes;
        } else if (type == QLatin1String("Basic Land")) {
            spec.options = kBasicLandTypes;
        } else if (!link.has(QStringLiteral("ValidTypes"))) {
            spec.reasons.append(QStringLiteral("choose:type-%1").arg(type.isEmpty() ? QStringLiteral("missing") : type));
        }
        if (link.has(QStringLiteral("ValidTypes"))) {
            spec.options = splitList(link.param(QStringLiteral("ValidTypes")));
        }
        for (const QString &invalid : splitList(link.param(QStringLiteral("InvalidTypes")))) {
            spec.options.removeAll(invalid);
        }
    }
    if (spec.reasons.isEmpty() && spec.options.isEmpty()) {
        spec.reasons.append(QStringLiteral("choose:no-options"));
    }
    return spec;
}

namespace
{

QStringList checkChoose(const ScriptAbility &ability, bool playerChosen)
{
    static const QSet<QString> typeKeys = {"Type", "ValidTypes", "InvalidTypes", "Defined", "AtRandom", "Secretly",
                                           "MostPrevalentInDefinedZone", "TypesFromDefined", "ChooseType2", "ChooseNoted"};
    static const QSet<QString> colorKeys = {"Defined",  "Exclude", "Random",  "TwoColors", "OrColors",
                                            "ColorsFrom", "ExcludeColorsFrom", "Choices", "UpTo"};
    const bool color = ability.api == QLatin1String("ChooseColor");
    QStringList reasons = checkLinkParams(ability, color ? colorKeys : typeKeys, playerChosen);
    // Another player making the choice, or one made from a target, would need a prompt for someone else.
    const QString defined = ability.param(QStringLiteral("Defined"), QStringLiteral("You")).trimmed();
    if (defined != QLatin1String("You")) {
        reasons.append(QStringLiteral("choose:defined"));
    }
    reasons.append(ChooseSpec::parse(ability).reasons);
    return reasons;
}

} // namespace

void registerChooseChecks(EffectRegistry &registry)
{
    EffectCheck check;
    check.check = checkChoose;
    registry.add(QStringLiteral("ChooseType"), check);
    registry.add(QStringLiteral("ChooseColor"), check);
}

} // namespace rules

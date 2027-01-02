#include "Bestiary.h"
#include "BeastMotion.h"
#include "Components/SkeletalMeshComponent.h"
#include "TwoBoneIK.h"
#include "RowanMotion.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace Bestiary
{
static Form IdentifyBase(const FString &Name, const FString &Family, bool Boss, int Zone)
{
    if (Name.IsEmpty())
        return {};
    if (Name.EndsWith(TEXT("Serpent")))
        return {Zone == 5 ? TEXT("EmberAdder") : TEXT("GrassAdder"), 94, 134};
    if (Name.EndsWith(TEXT("Eel")))
        return {TEXT("BrineEel"), 95, 154, 9};
    if (Name.EndsWith(TEXT("Grub")))
        return {TEXT("AmberGrub"), 119, 142};
    if (Name.EndsWith(TEXT("Toad")))
        return {TEXT("MarshToad"), 97, 128};
    if (Name.EndsWith(TEXT("Sprout")))
        return {TEXT("BriarSprout"), 77, 116};
    if (Name == TEXT("Sporeling Queen"))
        return {TEXT("SporeQueen"), 77, 129};
    if (Name == TEXT("Thicket Horror"))
        return {TEXT("BriarHorror"), 109, 155};
    if (Name.EndsWith(TEXT("Boar")))
        return {TEXT("FieldBoar"), 117, 126};
    if (Name.EndsWith(TEXT("Hare")) || Name.EndsWith(TEXT("Rabbit")))
        return {TEXT("GrassHare"), 104, 110};
    if (Name == TEXT("Dire Wolf Alpha"))
        return {TEXT("DireWolf"), 130, 156};
    if (Name.EndsWith(TEXT("Wolf")))
        return {Boss ? TEXT("WolfAlpha") : TEXT("DuskWolf"), 132, 145};
    if (Name.EndsWith(TEXT("Hound")) || Name.EndsWith(TEXT("Hellhound")) || Name.EndsWith(TEXT("Jackal")))
        return {Zone == 15 || Zone == 25 ? TEXT("PrismJackal") : TEXT("EmberHound"), 131, 151};
    if (Name.EndsWith(TEXT("Lynx")))
        return {TEXT("BriarLynx"), 116, 143};
    if (Name.EndsWith(TEXT("Bear")))
        return {TEXT("FrostBear"), 118, 151};
    if (Name.EndsWith(TEXT("Goat")))
        return {TEXT("CliffGoat"), 113, 147};
    if (Name.EndsWith(TEXT("Ram")))
        return {TEXT("CragRam"), 124, 147};
    if (Name.EndsWith(TEXT("Moose")))
        return {TEXT("ReedMoose"), 114, 151};
    if (Name.EndsWith(TEXT("Mammoth")))
        return {TEXT("FrostMammoth"), 152, 202};
    if (Name.EndsWith(TEXT("Salamander")))
        return {TEXT("LavaNewt"), 134, 164};
    if (Name.EndsWith(TEXT("Behemoth")) || Name.EndsWith(TEXT("Ravager")))
        return {TEXT("RiftRavager"), 130, 159};
    if (Name.EndsWith(TEXT("Bat")))
        return {TEXT("CaveBat"), 81, 114, 23};
    if (Name.EndsWith(TEXT("Eagle")))
        return {TEXT("PineEagle"), 94, 133, 24};
    if (Name.EndsWith(TEXT("Condor")))
        return {TEXT("ScarCondor"), 94, 133, 22};
    if (Name.EndsWith(TEXT("Phoenix")))
        return {TEXT("FirePhoenix"), 96, 159, 24};
    if (Name.EndsWith(TEXT("Roc")))
        return {TEXT("WindRoc"), 97, 143, 34};
    if (Name.EndsWith(TEXT("Stormhawk")))
        return {TEXT("StormHawk"), 94, 149, 31};
    if (Name.EndsWith(TEXT("Drake")))
        return {Zone == 9 ? TEXT("ThunderDrake") : TEXT("EmberDrake"), 137, 160, 16};
    if (Name.EndsWith(TEXT("Wyrm")) && Zone != 5)
        return {TEXT("FrostWyrm"), 133, 174, 21};
    if (Name.EndsWith(TEXT("Cinderwyrm")))
        return {TEXT("CinderWyrm"), 133, 174, 21};
    if (Name.EndsWith(TEXT("Wyvern")))
        return {TEXT("SkyWyvern"), 136, 167, 26};
    if (Name.EndsWith(TEXT("Gargoyle")))
        return {TEXT("RuinedGargoyle"), 136, 149, 8};
    if (Name.EndsWith(TEXT("Griffin")))
        return {TEXT("CliffGriffin"), 136, 163};
    if (Name.EndsWith(TEXT("Pegasus")))
        return {TEXT("CloudPegasus"), 122, 154};
    if (Name.EndsWith(TEXT("Manticore")))
        return {TEXT("FlameManticore"), 117, 158};
    if (Name.EndsWith(TEXT("Shark")))
        return {TEXT("ReefShark"), 135, 173, 9};
    if (Name.EndsWith(TEXT("Ray")))
        return {TEXT("VelvetRay"), 134, 165, 8};
    if (Name.EndsWith(TEXT("Leviathan")))
        return {Zone == 24 ? TEXT("FossilWhale") : TEXT("SeaLeviathan"), 142, 193, 16};
    if (Name.EndsWith(TEXT("Pressure Beast")))
        return {TEXT("PressureBeast"), 134, 161, 9};
    if (Name.EndsWith(TEXT("Lurker")))
        return {TEXT("NightLurker"), 137, 167, 11};
    if (Name.EndsWith(TEXT("Kraken")))
        return {TEXT("ScarletKraken"), 109, 165};
    if (Name == TEXT("Lake Horror"))
        return {TEXT("LakeHorror"), 109, 165};
    if (Name == TEXT("Mother of Still Waters") || (Zone == 24 && Name.EndsWith(TEXT("Mother"))))
        return {TEXT("StillMother"), 109, 165};
    if (Name.EndsWith(TEXT("Hydra")))
        return {TEXT("FoamHydra"), 119, 164};
    auto Ends = [&](const TCHAR *Word) { return Name.EndsWith(Word); };
    if (Ends(TEXT("Orc")))
        return {TEXT("DustOrc"), 76};
    if (Ends(TEXT("Troll")) || Ends(TEXT("Crusher")))
        return {TEXT("StoneTroll"), 89, 145};
    if (Name == TEXT("Bandit King"))
        return {TEXT("MountainKing"), 81};
    if (Ends(TEXT("Bandit")))
        return {TEXT("BriarBandit"), 71};
    if (Ends(TEXT("Yeti")))
        return {TEXT("SnowYeti"), 87};
    if (Name == TEXT("Ice Giant") || Name == TEXT("The Frozen One"))
        return {TEXT("IceGiant"), 86};
    if (Ends(TEXT("Wendigo")))
        return {TEXT("FeralWendigo"), 87};
    if (Ends(TEXT("Imp")))
        return {TEXT("CinderImp"), 62, 94, 36};
    if (Name == TEXT("Ash Walker Chief") || Ends(TEXT("Ashborn")))
        return {TEXT("AshCaptain"), 83};
    if (Ends(TEXT("Infernal")) || Name == TEXT("Infernal Titan"))
        return {TEXT("InfernalTitan"), 91};
    if (Name == TEXT("Fire Giant Warlord") || Name == TEXT("The Red Tyrant"))
        return {TEXT("FireWarlord"), 91};
    if (Ends(TEXT("Skeleton Lord")))
        return {TEXT("SkeletonLord"), 72};
    if (Ends(TEXT("Skeleton")))
        return {TEXT("BoneGuard"), 68};
    if (Ends(TEXT("Mummy")))
        return {TEXT("TombWalker"), 67};
    if (Ends(TEXT("Revenant")))
        return {TEXT("LostRevenant"), 76};
    if (Ends(TEXT("Hollow")) || Ends(TEXT("Shambler")) || Ends(TEXT("Wretch")) || Ends(TEXT("Ghoul")))
        return {TEXT("BogShambler"), 64};
    if (Ends(TEXT("Drowned")) || Name == TEXT("Drowned Wanderer"))
        return {TEXT("DrownedGuard"), 70};
    if (Name == TEXT("Drowned Admiral"))
        return {TEXT("DrownedAdmiral"), 84};
    if (Name == TEXT("Merfolk Warlord"))
        return {TEXT("ReefWarlord"), 78};
    if (Name == TEXT("The Drowned King"))
        return {TEXT("DrownedKing"), 69, 131, 17};
    if (Ends(TEXT("Naga")))
        return {TEXT("TideNaga"), 80};
    if (Ends(TEXT("Siren")))
        return {TEXT("DeepSiren"), 71};
    if (Name == TEXT("Harpy Matriarch"))
        return {TEXT("HarpyMatron"), 81, 161, 44};
    if (Ends(TEXT("Harpy")))
        return {TEXT("PeakHarpy"), 77, 149, 43};
    if (Ends(TEXT("Cultist")) || Ends(TEXT("Cantor")))
        return {TEXT("AshCultist"), 71, 123, 19, Casting::Cinder};
    if (Ends(TEXT("Lich")) || Name == TEXT("Lich King's Shade"))
        return {TEXT("PaleLich"), 75, 122, 18};
    if (Ends(TEXT("Shade")) || Ends(TEXT("Apparition")))
        return {TEXT("NightShade"), 73, 120, 23};
    if (Ends(TEXT("Wraith")) || Name == TEXT("Ice Wraith Lord"))
        return {TEXT("IceWraith"), 71, 125, 23};
    if (Ends(TEXT("Banshee")))
        return {TEXT("LostBanshee"), 68, 135, 23};
    if (Ends(TEXT("Specter")) || Ends(TEXT("Spirit")) || Name == TEXT("Spectral Guardian"))
        return {TEXT("GhostKnight"), 77, 128, 23};
    if (Zone == 10 && (Ends(TEXT("Warlord")) || Ends(TEXT("Champion")) || Ends(TEXT("Breaker"))))
        return {TEXT("NorthChampion"), 80};
    if (Ends(TEXT("Stormknight")) || Name == TEXT("Storm Knight Commander") || Ends(TEXT("Thunderborn")) ||
        Ends(TEXT("Juggernaut")))
        return {TEXT("StormKnight"), 89};
    if (Zone == 10 && (Ends(TEXT("King")) || Ends(TEXT("Lord"))))
        return {TEXT("StormKing"), 80};
    if (Ends(TEXT("Knight")) && Zone <= 23)
        return {TEXT("CrucibleKnight"), 80};
    if (Ends(TEXT("Cloudwalker")) || Name == TEXT("Tempest Lord"))
        return {TEXT("TempestLord"), 79, 136, 23, Casting::Lightning};
    if (Zone >= 31 && (Ends(TEXT("Designer")) || Ends(TEXT("Schemer")) || Ends(TEXT("Heddle Master"))))
        return {TEXT("SkyWeaver"), 74, 125, 17, Casting::Thread};
    if (Zone >= 31 && (Ends(TEXT("Loomguard")) || Ends(TEXT("Guard")) || Ends(TEXT("Master"))))
        return {TEXT("PatternGuard"), 78};
    if (Name == TEXT("Corrupted Treant"))
        return {TEXT("BlightTreant"), 110, 164};
    if (Ends(TEXT("Treant")))
        return {TEXT("GroveTreant"), 106, 153};
    if (Zone == 27 && Ends(TEXT("Creeper")))
        return {TEXT("CreepingRoot"), 104, 155};
    if (Zone == 27 && (Ends(TEXT("Warden")) || Ends(TEXT("Root")) || Name == TEXT("Root of All Scars")))
        return {TEXT("ScarWarden"), 107, 161};
    if (Ends(TEXT("Glacial")))
        return {TEXT("GlacialGolem"), 108, 163};
    if (Ends(TEXT("Magmite")))
        return {TEXT("VolcanicMagmite"), 108, 163};
    if (Name == TEXT("Impact Golem"))
        return {TEXT("ImpactGolem"), 109, 167};
    if (Zone == 7)
    {
        if (Ends(TEXT("Golem")))
            return {TEXT("GemGolem"), 108, 161};
        if (Ends(TEXT("Colossus")))
            return {TEXT("CrystalColossus"), 118, 184};
        if (Ends(TEXT("Guardian")) || Ends(TEXT("Sentinel")))
            return {TEXT("PrismTitan"), 108, 163};
        if (Ends(TEXT("Construct")))
            return {TEXT("QuartzConstruct"), 108, 163};
    }
    if (Ends(TEXT("Golem")))
        return {TEXT("HighGolem"), 104, 161};
    if (Zone == 10 && (Ends(TEXT("Colossus")) || Ends(TEXT("Titan"))))
        return {TEXT("SparkColossus"), 114, 179};
    if (Name == TEXT("Core Warden"))
        return {TEXT("CoreWarden"), 110, 165};
    if (Zone == 12 && Ends(TEXT("Brute")))
        return {TEXT("ShardBrute"), 117, 167};
    if (Zone == 13 && Ends(TEXT("Colossus")))
        return {TEXT("RiftColossus"), 112, 176};
    if (Zone == 13 && Ends(TEXT("Warden")))
        return {TEXT("ScarTitan"), 112, 173};
    if (Zone == 14 && (Ends(TEXT("Breaker")) || Ends(TEXT("Warden"))))
        return {TEXT("VolcanicMagmite"), 111, 168};
    if (Zone == 16 && (Ends(TEXT("Marshal")) || Ends(TEXT("Sentinel"))))
        return {TEXT("TwinMirror"), 107, 164};
    if (Zone == 17 && Ends(TEXT("Titan")))
        return {TEXT("SunshardTitan"), 112, 174};
    if ((Zone == 18 && Ends(TEXT("Giant"))) || (Zone == 20 && Ends(TEXT("Colossus"))))
        return {TEXT("UnlitColossus"), 112, 181};
    if (Zone == 21)
    {
        if (Ends(TEXT("Warden")) || Ends(TEXT("Colossus")))
            return {TEXT("GateColossus"), 111, 173};
        if (Ends(TEXT("Procession")) || Ends(TEXT("Sentinel")))
            return {TEXT("Processional"), 105, 161};
    }
    if (Zone == 23 && Ends(TEXT("Guardian")))
        return {TEXT("TwinMirror"), 109, 168};
    if (Zone == 30 && (Ends(TEXT("Guardian")) || Ends(TEXT("Titan")) || Ends(TEXT("Unbroken"))))
        return {TEXT("ScarTitan"), 111, 171};
    if (Zone == 5 && Ends(TEXT("Elemental")))
        return {TEXT("InfernoHeart"), 102, 159, 28, Casting::Cinder};
    if (Name == TEXT("Prism Elemental"))
        return {TEXT("PrismaticOne"), 103, 159, 32, Casting::Prism};
    if (Name == TEXT("Wind Elemental Lord"))
        return {TEXT("AuroraLord"), 103, 159, 36, Casting::Wind};
    if (Ends(TEXT("Djinn")))
        return {TEXT("BlueDjinn"), 102, 158, 33, Casting::Lightning};
    if (Name == TEXT("The Undying Storm"))
        return {TEXT("UndyingStorm"), 103, 161, 34, Casting::Lightning};
    if (Name == TEXT("Tempest Incarnate"))
        return {TEXT("TempestHeart"), 103, 161, 34, Casting::Wind};
    if (Name == TEXT("The Last Pyre"))
        return {TEXT("LastPyre"), 102, 158, 36, Casting::Cinder};
    if ((Zone == 19 && (Ends(TEXT("Judge")) || Ends(TEXT("Sovereign")))) ||
        (Zone == 23 && Ends(TEXT("Absence"))))
        return {TEXT("MidnightJudge"), 102, 159, 38, Casting::Void};
    if (Zone == 24 && (Ends(TEXT("Phantom")) || Ends(TEXT("Depthless"))))
        return {TEXT("BrinePhantom"), 102, 159, 31, Casting::Wind};
    if (Zone == 25 && (Ends(TEXT("Dissonant")) || Ends(TEXT("Warden"))))
        return {TEXT("Dissonant"), 104, 153, 26, Casting::Prism};
    if (Zone == 29 && (Ends(TEXT("Muted")) || Ends(TEXT("Warden"))))
        return {TEXT("MutedOne"), 104, 157, 32, Casting::Void};
    if (Zone == 28 && (Ends(TEXT("Echo")) || Ends(TEXT("Reverberation"))))
        return {TEXT("TimeEcho"), 104, 155, 33, Casting::Thread};
    if (Ends(TEXT("Fiend")))
    {
        if (Zone == 11)
            return {TEXT("InfernalTitan"), 91};
        return {TEXT("RazorFiend"), 137, 167};
    }
    if (Zone == 12 && Ends(TEXT("Stalker")))
        return {TEXT("AmberStalker"), 132, 147};
    if (Ends(TEXT("Stalker")) || Ends(TEXT("Hunter")) || Ends(TEXT("Runner")))
        return {TEXT("BorderStalker"), 131, 151};
    if (Zone == 19 && Ends(TEXT("Warden")))
        return {TEXT("ToothWarden"), 145, 184};
    if (Zone == 19 && Ends(TEXT("Herd")))
        return {TEXT("SableHerd"), 149, 185};
    if (Ends(TEXT("Beast")))
    {
        if (Zone == 29)
            return {TEXT("Soundshadow"), 133, 153};
        if (Name == TEXT("Ripple Beast"))
            return {TEXT("RippleLion"), 139, 158};
        if (Name == TEXT("Dark Loom Beast"))
            return {TEXT("DarkLoomBeast"), 147, 178};
        if (Name == TEXT("Entropy Beast"))
            return {TEXT("ChaosBeast"), 146, 168};
        if (Name == TEXT("Loom Heart Beast"))
            return {TEXT("PrimalHeart"), 144, 185};
        if (Zone >= 31)
            return {TEXT("LoomHound"), 133, 157};
        return {TEXT("IronBeast"), 143, 174};
    }
    if (Name == TEXT("The Wild Heart"))
        return {TEXT("PrimalHeart"), 147, 185};
    // Specific locations precede the ten suffixes shared by dungeon rolls.
    if (Ends(TEXT("Render")))
        return {TEXT("RuinRender"), 125, 174};
    if (Ends(TEXT("Maw")) || Name == TEXT("Maw of Soot"))
    {
        if (Name == TEXT("Maw of Soot"))
            return {TEXT("MawOfSoot"), 146, 174};
        if (Zone == 13)
            return {TEXT("CinderMaw"), 145, 174};
        return {TEXT("BoneMaw"), 145, 174};
    }
    if (Name == TEXT("Nestbound Horror"))
        return {TEXT("NestHorror"), 127, 164};
    if (Name == TEXT("Dissolution Horror"))
        return {TEXT("Dissolution"), 137, 178};
    if (Name == TEXT("Snap Point Terror"))
        return {TEXT("SnapTerror"), 132, 187, 15};
    if (Ends(TEXT("Horror")))
        return {TEXT("TempleHorror"), 142, 174};
    if (Ends(TEXT("Terror")))
        return {TEXT("DuskyTerror"), 125, 177, 18};
    if (Zone == 7 && Ends(TEXT("Crawler")))
        return {TEXT("ShardCrawler"), 117, 154};
    if (Zone == 11)
    {
        if (Ends(TEXT("Monster")))
            return {TEXT("UnlitColossus"), 112, 178};
        if (Ends(TEXT("Abomination")) || Ends(TEXT("Amalgam")))
            return {TEXT("Amalgam"), 127, 168};
        if (Ends(TEXT("Rift")) || Ends(TEXT("Remnant")))
            return {TEXT("RiftTear"), 134, 172};
        if (Ends(TEXT("Void")) || Ends(TEXT("Sentinel")))
            return {TEXT("VoidSentinel"), 137, 174};
    }
    if (Zone == 12 && Ends(TEXT("Crawler")))
        return {TEXT("RimCrawler"), 117, 154};
    if (Zone == 18 && Ends(TEXT("Wing")))
        return {TEXT("Gravewing"), 125, 177, 22};
    if (Zone == 19 && (Ends(TEXT("Devourer")) || Ends(TEXT("Eater"))))
        return {TEXT("HorizonEater"), 149, 187, 17};
    if (Zone == 20)
    {
        if (Ends(TEXT("Hunger")))
            return {TEXT("FirstHunger"), 146, 177};
        if (Ends(TEXT("Crawler")) || Name == TEXT("Crawlfather"))
            return {TEXT("CrawlFather"), 124, 165};
        if (Ends(TEXT("Choir")) || Name == TEXT("The Choir Below"))
            return {TEXT("ChoirBelow"), 135, 181};
        if (Ends(TEXT("Remnant")) || Name == TEXT("The Mouth Unending"))
            return {TEXT("UnendingMouth"), 147, 184};
    }
    if (Zone == 22 && Ends(TEXT("Eater")))
        return {TEXT("MemoryEater"), 136, 165};
    if (Zone == 26 && Ends(TEXT("Bloom")))
        return {TEXT("EntropyBloom"), 139, 168};
    if (Zone == 27 && Ends(TEXT("Rupture")))
        return {TEXT("Amalgam"), 133, 172};
    if (Zone == 28 && Ends(TEXT("Dweller")))
        return {TEXT("RiftTear"), 138, 174};
    if (Zone == 30 && (Ends(TEXT("Heart")) || Name == TEXT("Heart of the Wound")))
        return {TEXT("HeartOfWound"), 137, 181};
    if (Zone >= 31 && Ends(TEXT("Devourer")))
        return {TEXT("FringeEater"), 146, 178};
    if (Zone >= 31 && Ends(TEXT("Crawler")))
        return {TEXT("ShardCrawler"), 119, 163};
    if (Ends(TEXT("Wisp")))
        return {TEXT("GroveWisp"), 66, 79, 23, Casting::Wind};
    if (Ends(TEXT("Sprite")))
        return {TEXT("FrostSprite"), 72, 92, 24, Casting::Wind};
    if (Ends(TEXT("Shard")))
        return {TEXT("AvalancheShard"), 66, 81, 22, Casting::Prism};
    if (Ends(TEXT("Prism")))
        return {TEXT("CavePrism"), 83, 99, 28, Casting::Prism};
    if (Zone == 7 || Zone == 15)
    {
        if (Ends(TEXT("Watcher")))
            return {TEXT("ShardWatcher"), 89, 116, 29, Casting::Prism};
        if (Ends(TEXT("Echo")))
            return {TEXT("SkyEcho"), 86, 110, 28, Casting::Lightning};
    }
    if (Ends(TEXT("Sylph")))
        return {TEXT("CloudSylph"), 86, 114, 26, Casting::Wind};
    if (Ends(TEXT("Zephyr")))
        return {TEXT("Zephyr"), 84, 99, 28, Casting::Wind};
    if (Name == TEXT("Avatar of Infinity"))
        return {TEXT("InfinityAvatar"), 115, 144, 78, Casting::Void};
    if (Name == TEXT("The Faceted"))
        return {TEXT("Faceted"), 109, 139, 61, Casting::Prism};
    if (Name == TEXT("Twin Sight"))
        return {TEXT("TwinSight"), 99, 120, 50, Casting::Prism};
    if (Ends(TEXT("Repeater")))
        return {TEXT("GlassRepeater"), 96, 121, 46, Casting::Lightning};
    if (Zone == 16 && Ends(TEXT("Engine")))
        return {TEXT("ReflectionEngine"), 107, 138, 69, Casting::Prism};
    if (Zone == 17 && Ends(TEXT("Chorus")))
        return {TEXT("FacelessChorus"), 98, 124, 47, Casting::Void};
    if (Name == TEXT("The Many-Faced Witness"))
        return {TEXT("ManyWitness"), 113, 148, 58, Casting::Thread};
    if (Ends(TEXT("Censor")))
        return {TEXT("ScrollCensor"), 89, 110, 37, Casting::Thread};
    if (Zone == 22 && Ends(TEXT("Construct")))
        return {TEXT("ParadoxEngine"), 108, 139, 62, Casting::Lightning};
    if (Ends(TEXT("Resonant")))
        return {TEXT("NullResonance"), 86, 112, 39, Casting::Lightning};
    if (Ends(TEXT("Chorus")))
        return {TEXT("UnheardChorus"), 111, 143, 59, Casting::Void};
    if (Ends(TEXT("Undefined")))
        return {TEXT("UndefinedOne"), 106, 134, 43, Casting::Wind};
    if (Name == TEXT("The Flickering One") || Ends(TEXT("Flickerer")))
        return {TEXT("FlickeringOne"), 90, 119, 37, Casting::Lightning};
    if (Name == TEXT("The Voice at the Edge") || Ends(TEXT("Voice")))
        return {TEXT("EdgeVoice"), 103, 135, 55, Casting::Void};
    if (Ends(TEXT("Noise")))
        return {TEXT("AncientNoise"), 105, 138, 55, Casting::Lightning};
    if (Ends(TEXT("Frequency")) || Name == TEXT("Frequency's End"))
        return {TEXT("FrequencyEnd"), 109, 129, 59, Casting::Void};
    if (Zone == 30 && Ends(TEXT("Final")))
        return {TEXT("FirstAndFinal"), 126, 158, 82, Casting::Cinder};
    if (Name == TEXT("The Scarbound"))
        return {TEXT("Scarbound"), 97};
    if (Zone == 14 && (Ends(TEXT("Regent")) || Ends(TEXT("Tyrant"))))
        return {TEXT("RuptureRegent"), 85};
    if (Zone == 17 && Ends(TEXT("King")))
        return {TEXT("DoubledKing"), 85};
    if (Zone == 17 && Ends(TEXT("Herald")))
        return {TEXT("PrismHerald"), 89};
    if (Zone == 18 && Ends(TEXT("Forger")))
        return {TEXT("NightForger"), 86};
    if (Ends(TEXT("Archivist")) || Name == TEXT("The Archivist Eternal"))
        return {TEXT("ArchivistEternal"), 77, 130, 21, Casting::Thread};
    if (Zone == 23)
    {
        if (Ends(TEXT("Warden")))
            return {TEXT("EchoWarden"), 91};
        if (Ends(TEXT("Chancellor")))
            return {TEXT("DustChancellor"), 78, 134, 25, Casting::Cinder};
        if (Ends(TEXT("Sovereign")))
            return {TEXT("HollowSovereign"), 81, 131, 24};
    }
    if (Zone == 24 && Ends(TEXT("Wanderer")))
        return {TEXT("BrineWanderer"), 78, 132, 18};
    if (Zone == 28 && Ends(TEXT("Once-Slain")))
        return {TEXT("OnceSlain"), 70, 120};
    if (Zone == 29 && Ends(TEXT("Walker")))
        return {TEXT("FadeWalker"), 77, 143, 25};
    if (Zone >= 31)
    {
        if (Name == TEXT("The Weft King"))
            return {TEXT("WeftKing"), 96};
        if (Name == TEXT("The Pattern Lord"))
            return {TEXT("PatternLord"), 94};
        if (Name == TEXT("Alpha Sentinel"))
            return {TEXT("AlphaSentinel"), 93};
        if (Name == TEXT("Omega Warden"))
            return {TEXT("OmegaWarden"), 94};
        if (Ends(TEXT("Herald")) || Ends(TEXT("Sentinel")) || Ends(TEXT("Warden")))
            return {Zone < 43 ? TEXT("Threadborn") : TEXT("TruthKeeper"), 87};
        if (Ends(TEXT("Guardian")) || Name == TEXT("Guardian of the Edge") || Ends(TEXT("Defender")) ||
            Ends(TEXT("Breaker")))
            return {Zone < 43 ? TEXT("PatternGuard") : TEXT("PlanExecutor"), 91};
        if (Ends(TEXT("Fabricant")) || Ends(TEXT("Patternborn")))
            return {TEXT("Fabricant"), 88};
        if (Ends(TEXT("Executor")) || Ends(TEXT("Crafter")))
            return {TEXT("PlanExecutor"), 96};
        if (Ends(TEXT("Tangler")) || Ends(TEXT("Snarer")) || Ends(TEXT("Binder")))
            return {TEXT("Tangler"), 77, 128, 26, Casting::Thread};
        if (Ends(TEXT("Artificer")) || Name == TEXT("Star Weaver") || Name == TEXT("Future Weaver"))
            return {TEXT("StarDesigner"), 78, 142, 19, Casting::Lightning};
        if (Ends(TEXT("Stitcher")))
            return {TEXT("VoidStitcher"), 82, 139, 22};
        if (Ends(TEXT("Keeper")) || Ends(TEXT("Walker")))
            return {TEXT("TruthKeeper"), 86};
    }
    if (Zone >= 31)
    {
        if (Ends(TEXT("Seeker")))
            return {TEXT("ThreadSeeker"), 119, 151};
        if (Name == TEXT("Canyon Spinner"))
            return {TEXT("CanyonSpinner"), 119, 153};
        if (Name == TEXT("Pool Watcher"))
            return {TEXT("PoolWatcher"), 118, 158};
        if (Name == TEXT("Trap Spinner"))
            return {TEXT("TrapSpinner"), 131, 164};
        if (Ends(TEXT("Spinner")))
            return {TEXT("GrottoSpinner"), 119, 152};
        if (Name == TEXT("Tunnel Weaver"))
            return {TEXT("TunnelWeaver"), 117, 151};
        if (Name == TEXT("Primal Weaver"))
            return {TEXT("PrimalWeaver"), 120, 159};
        if (Name == TEXT("Razor Weaver"))
            return {TEXT("RazorWeaver"), 131, 165};
        if (Name == TEXT("Wake Rider"))
            return {TEXT("WakeRider"), 130, 163};
        if (Zone <= 34 && Ends(TEXT("Weaver")))
            return {TEXT("LoomWeaver"), 119, 152};
        if (Name == TEXT("Storm Threader"))
            return {TEXT("StormThreader"), 117, 148};
        if (Ends(TEXT("Threader")))
            return {TEXT("EmberThreader"), 117, 148};
        if (Ends(TEXT("Bobbin")))
            return {TEXT("SpoolBobbin"), 118, 151};
        if (Name == TEXT("The Eternal Spindle"))
            return {TEXT("EternalSpindle"), 123, 169};
        if (Name == TEXT("Shuttle Phantom"))
            return {TEXT("PhantomShuttle"), 127, 183, 18};
        if (Name == TEXT("The Endless Shuttle"))
            return {TEXT("EndlessShuttle"), 127, 183, 26};
        if (Name == TEXT("The Last Shuttle"))
            return {TEXT("LastShuttle"), 128, 191, 35};
        if (Ends(TEXT("Shuttle")))
            return {TEXT("TideShuttle"), 127, 183, 24};
    }
    if (Zone >= 31)
    {
        if (Name == TEXT("Dune Unraveler"))
            return {TEXT("DuneUnraveler"), 131, 182, 23};
        if (Name == TEXT("Cliff Unraveler"))
            return {TEXT("CliffUnraveler"), 131, 182, 26};
        if (Name == TEXT("The Threadbare"))
            return {TEXT("Threadbare"), 132, 184, 25};
        if (Name == TEXT("The Frayed One"))
            return {TEXT("FrayedOne"), 137, 191, 22};
        if (Name == TEXT("The Loose End"))
            return {TEXT("LooseEnd"), 135, 185, 21};
        if (Name == TEXT("Chaos Weaver"))
            return {TEXT("ChaosWeaver"), 138, 194, 28};
        if (Ends(TEXT("Knotter")))
            return {TEXT("Knotter"), 133, 181, 22};
        if (Ends(TEXT("Raveler")))
            return {TEXT("Raveler"), 134, 181, 26};
        if (Ends(TEXT("Tanglefoe")))
            return {TEXT("TangleFoe"), 134, 183, 27};
        if (Ends(TEXT("Splicer")))
            return {TEXT("Splicer"), 142, 186, 24};
        if (Ends(TEXT("Unmaker")) && Name != TEXT("The Unmaker"))
            return {TEXT("Unmaker"), 135, 188, 24};
    }
    if (Zone >= 31)
    {
        if (Name == TEXT("The Origin"))
            return {TEXT("TheOrigin"), 97, 199, 36, Casting::Origin};
        if (Name == TEXT("The Unmaker"))
            return {TEXT("TheUnmaker"), 92, 172, 39, Casting::Void};
        if (Name == TEXT("The Grand Architect"))
            return {TEXT("GrandArchitect"), 94, 178, 29, Casting::Thread};
        if (Name == TEXT("The Architect's Shadow"))
            return {TEXT("DesignerShadow"), 91, 173, 32, Casting::Void};
        if (Name == TEXT("Core Architect"))
            return {TEXT("CoreArchitect"), 91, 177, 34, Casting::Cinder};
        if (Name == TEXT("The World Weaver"))
            return {TEXT("WorldLoom"), 94, 181, 31, Casting::Origin};
        if (Ends(TEXT("Worldweaver")))
            return {TEXT("Worldweaver"), 87, 156, 25, Casting::Thread};
        if (Ends(TEXT("Realityborn")))
            return {TEXT("RealityBorn"), 86, 159, 28, Casting::Prism};
        if (Ends(TEXT("Architect")))
            return {TEXT("LoomArchitect"), 92, 165, 28, Casting::Thread};
        if (Name == TEXT("Heart of the Frontier"))
            return {TEXT("FrontierHeart"), 67, 141, 39, Casting::Thread};
        if (Name == TEXT("Heart of Unraveling"))
            return {TEXT("HeartUnraveled"), 71, 156, 36, Casting::Void};
        if (Name == TEXT("The Pole Star"))
            return {TEXT("PoleStar"), 72, 152, 57, Casting::Lightning};
        if (Name == TEXT("Core Engine"))
            return {TEXT("ShuttleCore"), 67, 145, 39, Casting::Cinder};
        if (Name == TEXT("End Point Watcher"))
            return {TEXT("EndWatcher"), 65, 136, 33, Casting::Prism};
        if (Name == TEXT("Origin Watcher"))
            return {TEXT("OriginWatcher"), 69, 148, 57, Casting::Thread};
    }
    if (Name.EndsWith(TEXT("Mantis")))
        return {TEXT("LeafMantis"), 115};
    if (Name == TEXT("Field Guardian"))
        return {TEXT("FieldGuardian"), 114, 151};
    if (Name.EndsWith(TEXT("Wasp")))
        return {TEXT("AmberWasp"), 106, 109, 44};
    if (Name.EndsWith(TEXT("Moth")))
        return {TEXT("NightMoth"), 106, 120, 42};
    if (Name.Contains(TEXT("Spider")) || Name.Contains(TEXT("Widow")) || Name.Contains(TEXT("Arachne")))
        return {Boss ? TEXT("PrismWidow") : TEXT("WoodWidow"), 112, 175};
    if (Name.EndsWith(TEXT("Beetle")))
        return {TEXT("SunBeetle"), 111, 145};
    return {};
}

Form Identify(const FString &Name, const FString &Family, bool Boss, int Zone)
{
    Form Shape = IdentifyBase(Name, Family, Boss, Zone);
    if (!Boss || !Shape.Mesh)
        return Shape;

    // A generated opponent can share a final boss's name. Select a new
    // sculpt only at the matching encounter. Keep distances and cast intact.
    struct Finale
    {
        int Zone;
        const TCHAR *Name;
        const TCHAR *Mesh;
    };
    static constexpr Finale Wardens[] = {
        {2, TEXT("Broodmother Arachne"), TEXT("BroodmotherArachne")},
        {3, TEXT("Frost Wyrm"), TEXT("SummitWyrm")},
        {4, TEXT("Lich King's Shade"), TEXT("LichKingsShade")},
        {5, TEXT("Infernal Titan"), TEXT("CalderaTitan")},
        {6, TEXT("The Frozen One"), TEXT("FrozenOne")},
        {9, TEXT("Tempest Lord"), TEXT("EyeOfStorm")},
        {12, TEXT("Fault Stalker"), TEXT("FaultStalker")},
        {13, TEXT("Cinder Maw"), TEXT("CinderFurnace")},
        {14, TEXT("The Red Tyrant"), TEXT("RedTyrant")},
        {16, TEXT("The Reflection Engine"), TEXT("MirrorEngine")},
        {18, TEXT("Hollow Giant"), TEXT("HollowGiant")},
        {19, TEXT("Night Sovereign"), TEXT("NightSovereign")},
        {20, TEXT("The Mouth Unending"), TEXT("MouthUnending")},
        {21, TEXT("The Stone Procession"), TEXT("StoneProcession")},
        {22, TEXT("The Archivist Eternal"), TEXT("EternalArchivist")},
        {23, TEXT("The Hollow Sovereign"), TEXT("EmptyThrone")},
        {24, TEXT("Mother of Still Waters"), TEXT("MotherStillWaters")},
        {25, TEXT("The Unheard Chorus"), TEXT("SilentChoir")},
        {26, TEXT("The Voice at the Edge"), TEXT("VoiceAtEdge")},
        {27, TEXT("Root of All Scars"), TEXT("RootAllScars")},
        {28, TEXT("The Eternal Reverberation"), TEXT("EternalEcho")},
        {29, TEXT("The Silent Warden"), TEXT("SilentWarden")},
        {30, TEXT("The First and Final"), TEXT("ScarOrigin")},
        {34, TEXT("The Wild Heart"), TEXT("WildHeart")},
        {35, TEXT("Guardian of the Edge"), TEXT("EdgeGuardian")},
        {41, TEXT("The Fate Tangler"), TEXT("FateTangler")},
        {46, TEXT("The Grand Designer"), TEXT("GrandDesigner")},
        {48, TEXT("The Seam Keeper"), TEXT("SeamKeeper")},
    };
    for (const Finale &Entry : Wardens)
    {
        if (Zone == Entry.Zone && Name == Entry.Name)
        {
            Shape.Mesh = Entry.Mesh;
            break;
        }
    }
    return Shape;
}

namespace
{
using V = FVector;
using T = FTransform;
constexpr double Circle = 2 * UE_DOUBLE_PI;

double Ease(double Time, double A, double B)
{
    return FMath::SmoothStep(A, B, Time);
}

double Beat(double Time, double Start, double Peak, double Release, double End)
{
    return Ease(Time, Start, Peak) * (1 - Ease(Time, Release, End));
}

FName Key(const TCHAR *Stem, int Side)
{
    return FName(*(FString(Stem) + (Side < 0 ? TEXT("Near") : TEXT("Far"))));
}

// Edit a hierarchy in stage space using the original bind vectors, independent
// of the FBX bone roll. Children follow their parent until explicitly posed.
// This scratch pose has no access to the visible component.
struct Skeleton
{
    const FReferenceSkeleton &Ref;
    FName Model;
    TArray<T> Local;
    T Basis = T::Identity;
    bool HasClip = false;

    Skeleton(const FReferenceSkeleton &Bones, FName Name)
        : Ref(Bones), Model(Name), Local(Ref.GetRefBonePose())
    {
        const V Forward = At(TEXT("Forward"));
        ensureAlwaysMsgf(Forward.Size() > .1, TEXT("Missing reference axis on %s"), *Name.ToString());
        Basis = T(FRotator(0, -90 - Forward.Rotation().Yaw, 0), V::ZeroVector,
                  V(100. / FMath::Max(.1, Forward.Size())));
    }
    explicit Skeleton(USkinnedMeshComponent *Mesh)
        : Skeleton(Mesh->GetSkinnedAsset()->GetRefSkeleton(), Mesh->GetSkinnedAsset()->GetFName()) {}

    int Index(FName Name) const
    {
        return Ref.FindBoneIndex(Name);
    }
    bool Has(FName Name) const
    {
        return Index(Name) != INDEX_NONE;
    }
    T Frame(int I, bool Rest = false) const
    {
        if (I == INDEX_NONE)
            return Basis;
        return (Rest ? Ref.GetRefBonePose()[I] : Local[I]) * Frame(Ref.GetParentIndex(I), Rest);
    }
    V At(FName Name, bool Rest = false) const
    {
        return Frame(Index(Name), Rest).GetLocation();
    }
    void Set(int I, const T &World)
    {
        Local[I] = World.GetRelativeTransform(Frame(Ref.GetParentIndex(I)));
        Local[I].NormalizeRotation();
    }
    void Move(FName Name, V Delta, double Roll = 0, double Yaw = 0, double Bank = 0)
    {
        const int I = Index(Name);
        if (I == INDEX_NONE)
            return;
        T Pose = Frame(I);
        Pose.AddToTranslation(Delta);
        Pose.SetRotation(FRotator(Bank, Yaw, Roll).Quaternion() * Pose.GetRotation());
        Set(I, Pose);
    }
    void Turn(FName Name, double Roll, double Yaw = 0, double Bank = 0)
    {
        Move(Name, V::ZeroVector, Roll, Yaw, Bank);
    }
    // Something put away or not there yet. Everything that hangs on the bone goes with it.
    void Grow(FName Name, double Size)
    {
        const int I = Index(Name);
        if (I != INDEX_NONE)
            Local[I].SetScale3D(V(FMath::Max(Size, .001)));
    }
    // Bend in the original knee plane while preserving both segment lengths.
    // Keep the toe orientation independent of the shin.
    void Limb(const FString &Name, V Shift, double Toe)
    {
        const int A = Index(*Name), B = Index(*(Name + TEXT("Shin"))), C = Index(*(Name + TEXT("Foot")));
        Reach(A, B, C, Shift, Toe);
    }
    void Reach(int A, int B, int C, V Shift, double Toe, double Twist = 0)
    {
        if (A == INDEX_NONE || B == INDEX_NONE || C == INDEX_NONE)
            return;
        T Upper = Frame(A, true), Lower = Frame(B, true), Paw = Frame(C, true);
        const V U = Lower.GetLocation() - Upper.GetLocation();
        const V W = Paw.GetLocation() - Lower.GetLocation();
        const V Start = Frame(A).GetLocation();
        const V Goal = Paw.GetLocation() + Shift - Start;
        const double L = U.Size(), R = W.Size();
        const double D = FMath::Clamp(Goal.Size(), FMath::Abs(L - R) + .03, L + R - .03);
        const V Axis = Goal.GetSafeNormal();
        const V Pole = V::VectorPlaneProject(U, (U + W).GetSafeNormal());
        Upper.SetLocation(Start);
        Lower.SetLocation(Start + U);
        Paw.SetLocation(Start + U + W);
        AnimationCore::SolveTwoBoneIK(Upper, Lower, Paw, Start + Pole, Start + Axis * D, false, 1., 1.);
        Paw.SetRotation(FRotator(0, Twist, Toe).Quaternion() * Paw.GetRotation());
        Set(A, Upper);
        Set(B, Lower);
        Set(C, Paw);
    }
    T Placement(V Location, double Size) const
    {
        T World = Basis;
        World.SetLocation(Location);
        World.MultiplyScale3D(V(Size));
        return World;
    }
    // Only shot-specific film rigs accept direct bone edits after this pass.
    void PublishFilm(UPoseableMeshComponent *Rig, V Location, double Size)
    {
        Rig->BoneSpaceTransforms = MoveTemp(Local);
        Rig->SetWorldTransform(Placement(Location, Size));
        Rig->MarkRefreshTransformDirty();
        Rig->RefreshBoneTransforms();
    }
};

} // namespace
double Thrown(double Struck, double Force)
{
    return Struck < 0 ? 0. : 27 * Force * (1 - FMath::Cube(1 - FMath::Clamp(Struck / .42, 0., 1.)));
}
namespace
{
struct Motion
{
    const Cue &Q;
    const double Time, Wind, Hit, Snap, Recover, Flinch, Breath, Step, Run;
    double Height = 0;
    double Offset = 0;
    double Landing = 0;
    bool Grounded = true;
    bool Rooted = false; // Somebody who works where they stand.
    Casting Art = Casting::Beam;
    Motion(const Cue &In)
        : Q(In), Time(In.Clock + In.Phase), Wind(Beat(Q.HurtTime, 0, .225, .242, Rowan::Contact)),
          Hit(Beat(Q.HurtTime, .24, Rowan::Contact, .417, .79)),
          Snap(Beat(Q.HurtTime, .282, Rowan::Contact, .4, .58)),
          Recover(Beat(Q.HurtTime, .39, .515, .52, .92)),
          Flinch(Beat(Q.HitTime, Rowan::Contact, .466, .48, .71) * (1 - Hit)), Breath(sin(Time * 2.84)),
          Step(-566 * Q.Approach / (Q.Stride * Q.Size)), Run(Ease(Q.Approach, 0, .155))
    {
    }
    // Shock travels a little farther down each plume than it does through
    // the shoulders. The next attack takes precedence over the recoil.
    double Aftershock(double Lag) const
    {
        return Beat(Q.HitTime - Lag, Rowan::Contact, .454, .471, .737) * (1. - Hit);
    }
    void StepLeg(Skeleton &M, const FString &Leg, double Phase, double HeightZ, double Pitch,
                 double Shift = 0, double Rise = 0) const
    {
        // Step is signed ground distance, in unscaled strides. During
        // support the paw's displacement exactly cancels root travel.
        // Divide the last two steps so every foot can finish at its guard
        // mark. Merely attenuating a walk cycle lets the feet slide there.
        const double PhaseOffset = Phase - floor(Phase);
        constexpr double HalfStance = .154;
        const double Penultimate = -(PhaseOffset < .35 ? 2. : 1.) - PhaseOffset;
        const double Last = .5 * Penultimate;
        double From = floor(Step + PhaseOffset + HalfStance) - PhaseOffset;
        double To = From + 1;
        if (Step >= Penultimate - HalfStance)
        {
            const bool Final = Step >= Last - HalfStance;
            From = Final ? Last : Penultimate;
            To = Final ? 0. : Last;
        }
        const double U = Ease(Step, From + HalfStance, To - (To == 0. ? .075 : HalfStance));
        const double Heel = sin(UE_DOUBLE_PI * U);
        const double Reach = Step - FMath::Lerp(From, To, U);
        M.Limb(Leg, V(0, Shift + Reach * Q.Stride, Rise + HeightZ * Heel),
               Pitch * Heel * (2 * U - 1));
    }
    // The root goes to the mark measured at contact, independent of the
    // moving elbow/weapon after the blow. A fixed mark prevents foot skating.
    double GroundY() const
    {
        if (Rooted)
            return Q.Mark;
        const double Weight = Beat(Q.HurtTime, .205, Rowan::Contact, .474, .791);
        return FMath::Lerp(Q.Mark + Offset + 20 * Flinch + 19 * Wind, Landing, Weight);
    }
    // Shift the toes in the opposite direction to the body during stance.
    // On a charge each foot leaves its original mark, then lands under the
    // new centre of mass. Break contact in alternating sets on the way back.
    void Bound(Skeleton &M, const FString &Leg, double Phase, bool Front, double Leap, double Fold,
               double Splay = 0, double StepHeight = 24) const
    {
        const double T0 = Q.HurtTime;
        const double Drive = (Q.Mark - GroundY()) / Q.Size;
        const double Order = FMath::Frac(Phase);
        const double TakeOff = .178 + (Front ? 0 : .073) + Order * .027;
        const double Touch = .368 + (Front ? 0 : .074) + Order * .046;
        const double Air = Ease(T0, TakeOff, Touch);
        const double Kick = sin(Air * UE_DOUBLE_PI);
        const double Back = Ease(T0, .426 + .129 * Order, .676 + .154 * Order);
        const double Lift = sin(Back * UE_DOUBLE_PI);
        const double Goal = (Q.Mark - Landing) / Q.Size;
        double Plant = Drive - Goal * Air * (1 - Back);
        Plant = FMath::Clamp(Plant, -32., 32.);
        const double Up = Leap * (Kick + .66 * Lift) + Fold;
        StepLeg(M, Leg, Phase, StepHeight, 21, Plant + Splay, Up);
        M.Turn(*(Leg + TEXT("Foot")), 32 * Kick - 21 * Lift);
    }

    void Serpent(Skeleton &M)
    {
        const bool Eel = !M.Has(TEXT("Curl5"));
        const double Slither = sin(Step * Circle);
        const double Dive = Beat(Q.HurtTime, .161, .31, .336, .51);
        if (Eel)
            Height = sin(Time * 4.5) * 9 + 44 * Wind + 27 * Hit + 23 * Recover;
        M.Move(TEXT("Body"), V(Slither * 7 * Run, -8 * Hit, Breath * 2),
               (Eel ? 9 : 3) * Wind + (Eel ? 11 : -3) * Hit + 5 * Flinch,
               11 * Slither * Run + 6 * Wind - 5 * Hit);
        // Release the bend near the ground before the neck and head snap
        // level. The return wave propagates back into the supporting loop.
        const double Strike[] = {-9, -21, -35, -14, 38, 32, 9};
        const double Prime[] = {4, 10, 1, -3, -15, -12, 14};
        const double Swim[] = {7, -24, -47, -12, 29, 29, 22};
        for (int I = 0; I < 7; ++I)
        {
            const double Wave = sin(4 * Time - .61 * I);
            const double Lead =
                Beat(Q.HurtTime, .19 + .013 * I, .325 + .008 * I, .411 + .014 * I, .739 + .019 * I);
            M.Turn(*FString::Printf(TEXT("Coil%d"), I),
                   (Eel ? 3 : 1.3) * Wave + Prime[I] * Wind + (Eel ? Swim[I] : Strike[I]) * Lead,
                   3 * sin(Time * 3 - I * .55) + (Run * 11 + 3 * Recover) * sin(Step * Circle - I * .7));
            M.Turn(*FString::Printf(TEXT("Curl%d"), I),
                   (Eel ? 15 : 1.4) * sin(4.6 * Time - .96 * I) - (Eel ? 4 : 1) * Dive,
                   (Run * 11 + 3) * sin(Time * 6 - I * .92) + (I < 3 ? 4 : -4) * Hit);
        }
        M.Turn(TEXT("Head"), -6 * Breath + 16 * Wind - 13 * Hit + 7 * Flinch - 9 * Recover,
               -7 * Slither * Run);
        M.Turn(TEXT("Chin"), 9 + 6 * Breath - 50 * Wind - 19 * Dive + 13 * Snap);
        M.Move(TEXT("Tongue"), V(0, 4 - 9 * sin(8 * Time) - 19 * Wind, 0), 9 * sin(Time * 12));
    }

    void Grub(Skeleton &M)
    {
        // The trailing segments bunch together and a wave lifts the mandibles.
        const double T = Q.HurtTime;
        M.Move(TEXT("Body"), V(0, 0, 1 + Breath), 10 * Flinch - 8 * Wind + 4 * Run * sin(Step * Circle));
        for (int I = 0; I < 6; ++I)
        {
            const double Pulse = Beat(T, .079 + .036 * I, .195 + .036 * I, .24 + .036 * I, .537 + .042 * I);
            const double Crawl = sin(Step * Circle - I * .88) * Run;
            M.Move(*FString::Printf(TEXT("Ring%d"), I),
                   V(3 * sin(Time * 3 - .8 * I), 10 * Crawl + 4 * I * Wind - 5 * I * Pulse,
                     (1 + I * 1.2) * FMath::Max(0., Crawl) + I * I * 1.83 * Pulse + (I + 1) * .57 * Breath),
                   Pulse * I * 4 - 2 * Wind * I, Crawl * 5);
        }
        M.Turn(TEXT("Head"), -15 * Hit + 29 * Wind - 9 * Recover + 7 * Breath);
        for (int S : {-1, 1})
            M.Turn(Key(TEXT("Pincer"), S), 8 * Breath + 15 * Hit, S * (4 + 36 * Wind - 13 * Snap));
    }

    void Toad(Skeleton &M)
    {
        const double Hop = Run * FMath::Max(0., sin(Step * Circle));
        const double Leap = Beat(Q.HurtTime, .20, .306, .318, .448);
        Height = 32 * Hop + 29 * Leap + 17 * Beat(Q.HurtTime, .49, .6, .618, .774);
        M.Move(TEXT("Body"), V(0, 9 * Wind - 16 * Hit, 2 * Breath - 17 * Wind - 6 * Hit + 13 * Leap),
               9 * Hop - 9 * Wind + 9 * Hit + 8 * Flinch - 5 * Recover);
        M.Turn(TEXT("Head"), 4 * Breath + 18 * Wind + 6 * Hit - 11 * Recover);
        M.Turn(TEXT("Chin"), 4 - 24 * Wind - 28 * Hit + 2 * Breath);
        M.Move(TEXT("Sac"), V(0, -6 * Wind, -7 * Wind + 5 * Breath));
        const double Stick = Beat(Q.HurtTime, .304, Rowan::Contact, .421, .563);
        M.Move(TEXT("Lick"), V(0, -41 * Stick, -13 * Stick));
        M.Move(TEXT("Tip"), V(0, -46 * Stick, -15 * Stick));
        for (int S : {-1, 1})
        {
            Bound(M, Key(TEXT("Front"), S).ToString(), S < 0 ? .0 : .28, true, 14, 13 * (Hop + Leap));
            Bound(M, Key(TEXT("Hind"), S).ToString(), S < 0 ? .23 : .43, false, 8, 7 * Hop,
                  22 * Hop + 28 * Leap - 13 * Recover);
        }
    }

    void Plant(Skeleton &M)
    {
        const bool Maw = M.Has(TEXT("Chin"));
        const bool Cap = M.Has(TEXT("Cap"));
        const double Roll = Run * sin(Step * Circle);
        Height = (Maw ? 12 : 23) * Beat(Q.HurtTime, .222, .315, .332, .422);
        M.Move(TEXT("Body"), V(8 * Roll, 0, 3 * Breath - 8 * Wind + 6 * Hit),
               6 * Wind + (Maw ? -9 : 4) * Hit + 9 * Flinch, 12 * Wind - 14 * Hit + 6 * Roll);
        for (int I = 0; I < 4; ++I)
        {
            const double Drive =
                Beat(Q.HurtTime, .164 + .034 * I, .3 + .026 * I, .408 + .026 * I, .64 + .049 * I);
            const double Bend = I < 2 ? -1 : 1;
            M.Turn(*FString::Printf(TEXT("Stem%d"), I),
                   3 * sin(Time * 3 - I * .96) +
                       Bend * ((Maw   ? 29
                                : Cap ? 4
                                      : 9) *
                                   Drive -
                               (Maw ? 16 : 9) * Wind) +
                       3 * Roll,
                   4 * Breath);
        }
        M.Turn(TEXT("Head"), -5 * Breath + 19 * Wind + 3 * Hit - 15 * Recover - 6 * Roll,
               -14 * Wind + 11 * Hit);
        M.Turn(TEXT("Cap"), 5 * Breath - 17 * Wind + 8 * Hit + 16 * Recover);
        M.Turn(TEXT("Bud"), 9 * sin(5 * Time) - 32 * Wind + 21 * Hit);
        M.Turn(TEXT("Chin"), -39 * Wind + 14 * Snap - 23 * Recover);
        for (int S : {-1, 1})
        {
            const double Strike = (S < 0 ? 1. : Cap ? .83 : .23);
            const double Whip = Strike * Beat(Q.HurtTime, .208, .362, .424, .681);
            M.Turn(Key(TEXT("Vine"), S),
                   7 * sin(4 * Time + S) + 28 * Wind + Strike * (19 * Hit - 16 * Recover),
                   S * (16 * Wind - 11 * Snap));
            M.Move(Key(TEXT("Hook"), S),
                   V(0,
                     (Maw   ? -12
                      : Cap ? -65
                            : -45) *
                         Whip,
                     8 * Whip),
                   -3 * Breath - 12 * Wind + Strike * (-9 * Hit - 8 * Snap + 18 * Recover), -S * 13 * Hit);
            for (int I = 0; I < 2; ++I)
                Bound(M, Key(I == 0 ? TEXT("Root0") : TEXT("Root1"), S).ToString(),
                      FMath::Frac((S < 0 ? .0 : .54) + .43 * I), I == 0, 26, 2 * Wind);
        }
    }

    void Beast(Skeleton &M)
    {
        const bool Hare = M.Has(TEXT("Cottontail"));
        const bool Tusk = M.Has(TEXT("Matriarch"));
        const bool Boar = !Hare && !M.Has(TEXT("Neck"));
        const bool Grazer = M.Has(TEXT("Grazer"));
        const bool Bear = M.Has(TEXT("Bruin"));
        const bool Lizard = M.Has(TEXT("Lizard"));
        const bool Charge = Tusk || Boar || Grazer;
        if (M.Has(TEXT("FlightNear")))
            Pinions(M, Time * 8.17, .36 * Hit + .42 * (1 - Run) * (1 - Hit));
        const bool Cat = M.Has(TEXT("Prowler")) || M.Has(TEXT("Stalk"));
        const double Gallop = sin(Step * Circle) * Run;
        const double Rear = Beat(Q.HurtTime, .058, .216, .239, .356);
        const double Land = Beat(Q.HurtTime, .34, .441, .454, .592);
        const double Air = Beat(Q.HurtTime, .205, .298, .313, .445);
        const double BoundBack = Beat(Q.HurtTime, .481, .59, .613, .788);
        const double Spring = M.Has(TEXT("FlightNear")) ? 43
                              : Hare                    ? 46
                              : Cat                     ? 39
                              : Charge                  ? 5
                              : Bear                    ? 14
                                                        : 21;
        Height = Spring * (Air + .55 * BoundBack) + (Hare   ? 37
                                                     : Cat  ? 20
                                                     : Tusk ? 2
                                                            : 7) *
                                                        FMath::Max(0., Gallop);
        // Short-necked grazers and the boar need clearance under the
        // muzzle. Fold the forefoot back until the snout rises into the
        // charge, releasing before contact to preserve the original strike.
        const bool LowHead =
            Boar || (Grazer && M.At(TEXT("Head"), true).Z - M.At(TEXT("Neck"), true).Z < 30.);
        const double Brace = LowHead ? Beat(Q.HurtTime, .036, .19, .255, .374) : 0.;
        const double Pitch = Charge ? (Grazer ? -5 * Wind - 11 * Hit : -4 * Wind + 4 * Snap)
                                    : (Bear ? 24 : 12) * Rear + 5 * Air - (Lizard ? 1 : 7) * Land;
        // The meadow clips own the weight shift, bite and ear follow-through.
        // Keep the gait, breathing, changing support and reactive aim live.
        const V Shift = M.HasClip ? V::ZeroVector : V(0, 9 * Wind - 11 * Hit, -(Charge ? 8 : 13) * Wind - 5 * Land);
        M.Move(TEXT("Body"),
               Shift + V(4 * Gallop, 0, 2 * Breath + (Tusk ? 2 : 4) * Gallop + 5 * Brace),
               Pitch + 3 * Brace + 4 * Flinch + (Hare ? 8 : 3) * Gallop, -4 * Gallop + 4 * Wind - 5 * Hit);
        M.Turn(TEXT("Spine"),
               2 * Breath - 4 * Gallop - (Charge ? 3 : 9) * Wind + (Lizard ? 17 : 5) * Hit + 3 * Flinch -
                   (Bear ? 5 : 1) * Recover,
               -4 * Wind + 3 * Hit, 4 * Gallop);
        M.Turn(TEXT("Neck"), (Grazer ? -24
                              : Tusk ? -4
                                     : 9) *
                                     Wind +
                                 (Tusk     ? 0
                                  : Grazer ? -9
                                  : Lizard ? 13
                                           : 1) *
                                     Snap -
                                 2 * Breath + 5 * Flinch);
        const double Bite = M.HasClip ? 0. :
            (Boar ? -9 : Charge ? -13 : Hare ? 17 : 20) * Wind +
            (Boar ? 19 : Grazer ? 6 : Hare ? -7 : Tusk ? 1 : -6) * Snap - 6 * Recover;
        M.Turn(TEXT("Head"), Bite + 4 * Breath - 5 * Gallop + 8 * Brace, 7 * Flinch);
        M.Turn(TEXT("Chin"), 4 * Breath - 31 * Wind - 23 * Air + 18 * Snap - 12 * Recover);
        M.Turn(TEXT("Tail"), 13 * sin(Time * 6) + 22 * Wind - 18 * Hit, 19 * sin(Time * 4.4));
        for (int I = 0; I < 5; ++I)
            M.Turn(*FString::Printf(TEXT("Brush%d"), I),
                   6 * sin(Time * 4.2 - I * .81) + 5 * Gallop + 9 * Wind - 7 * Hit,
                   (Lizard ? 15 : 6) * sin(Time * 4.85 - .78 * I) + 9 * Run * sin(Step * Circle - .52 * I));
        if (Tusk)
            for (int I = 0; I < 6; ++I)
                M.Turn(*FString::Printf(TEXT("Trunk%d"), I),
                       3 * sin(Time * 3.32 - I * .8) +
                           (I == 0   ? 32
                            : I == 1 ? 14
                                     : 1) *
                               Wind +
                           (I < 3 ? -3 : 9) * Beat(Q.HurtTime, .153 + .027 * I, .328 + .026 * I,
                                                   .41 + .026 * I, .72 + .019 * I),
                       3 * sin(Time * 3 - I * .42) + 3 * Wind, (I < 3 ? 1 : -2) + 2 * Snap);
        for (int S : {-1, 1})
        {
            if (M.Has(Key(TEXT("Filament0"), S)))
                for (int I = 0; I < 6; ++I)
                    M.Turn(*FString::Printf(TEXT("Filament%d%s"), I, S < 0 ? TEXT("Near") : TEXT("Far")),
                           11 * sin(Time * 6 - I * .73) + 19 * Rear - 13 * Snap, S * (11 * Wind - 18 * Hit));
            M.Turn(Key(TEXT("Ear"), S),
                   (Hare ? 9 : 4) * sin(Time * 4.71 + S) + 6 * Flinch +
                       (M.HasClip ? 0. : (Hare ? 34 : 16) * Wind + (Hare ? 22 : 9) * Air - 13 * Land),
                   S * (7 * Breath - (M.HasClip ? 0. : 13 * Hit)));
            const double Near = S < 0 ? 0. : 1.;
            const double P = (Hare ? .082 : Tusk ? .47 : .35) * Near;
            const double Reach = (Cat ? 23 : Bear ? 21 : Hare ? 14 : 9) * (Air + .61 * Snap);
            // The meadow pair have low hips. A full wolf stride would lift
            // a rear hock past the knee just before the foot plants.
            const bool ShortLegs = Hare || Boar;
            Bound(M, Key(TEXT("Front"), S).ToString(), P, true, Charge ? 15 : 24,
                  (Bear     ? 46
                   : Charge ? 0
                            : 18) *
                          Rear +
                      (Cat ? 18 : 9) * Air,
                  17 * Brace - Reach, ShortLegs ? 13 : 24);
            Bound(M, Key(TEXT("Hind"), S).ToString(), FMath::Frac(.49 + P), false, Charge ? 14 : 19,
                  (Hare ? 13 : 6) * Air, (Hare ? 26 : 17) * Air, ShortLegs ? 11 : 24);
        }
    }

    void Pinions(Skeleton &M, double Wingbeat, double Fold)
    {
        for (int S : {-1, 1})
        {
            const double T = Wingbeat + S * .115;
            const double Down = sin(T);
            const double Sweep = cos(T);
            const double Upstroke = FMath::Max(0., Sweep);
            M.Turn(Key(TEXT("Flight"), S), 5 * Sweep - 9 * Recover, -S * (11 * Down + 14 * Fold),
                   S * ((29 * Down - 7) * (1 - Fold * .69) + 12 * Wind - 38 * Fold + 15 * Recover));
            M.Turn(Key(TEXT("Wrist"), S), -8 * cos(T - .53) - 14 * Wind, S * (17 * Upstroke + 23 * Fold),
                   S * (14 * sin(T - .75) - 16 * Upstroke - 12 * Fold));
            M.Turn(Key(TEXT("Fan"), S), 5 + 18 * sin(T - 1.32) - 13 * Fold,
                   S * (13 * cos(T - .97) + 8 * Recover), S * (11 * sin(T - 1.35) - 13 * Upstroke));
        }
    }

    void Flight(Skeleton &M)
    {
        const bool Drake = M.Has(TEXT("Rudder0"));
        const bool Bat = M.Has(TEXT("EarNear"));
        const bool Bird = M.Has(TEXT("Bill"));
        const double T = Q.HurtTime;
        const double Wingbeat = Time * (Bat ? 19. : Drake ? 8.2 : 11.7);
        const double Glide = Beat(T, .182, .324, .421, .537);
        const double Bank = Beat(T, .052, .228, .242, .38) - Beat(T, .443, .624, .65, .948);
        const double Plunge = Beat(T, .242, .371, .41, .586);
        const double Flare = Beat(T, .381, .51, .588, .828);
        Height = -8 * sin(Wingbeat - .4) + (36 + 25 * sin(Time * 1.4)) * Q.Approach + 42 * Wind +
                 (Bird ? 13 : Drake ? 3 : -13) * Plunge + (Bird ? 38 : 24) * Flare + 6 * Breath;
        M.Move(TEXT("Body"), V(16 * Bank, 0, 0),
               4 * Breath + 7 * Wind + (Bird ? 18 : -7) * Hit + 13 * Flinch + 3 * Flare, -12 * Bank,
               19 * Bank);
        M.Turn(TEXT("Breast"), -3 * cos(Wingbeat) + 6 * Wind - 6 * Plunge - 5 * Recover, 8 * Bank);
        M.Turn(TEXT("Neck"), 5 * Breath - 9 * Wind - (Bird ? 26 : 6) * Plunge + 9 * Flare);
        M.Turn(TEXT("Head"), -4 * Breath + (Bird ? -12 : 11) * Wind + (Drake ? 16 : 4) * Snap - 8 * Recover,
               5 * Bank);
        M.Turn(TEXT("Chin"), -31 * Wind - 28 * Glide + 38 * Snap + 3 * Breath);
        M.Turn(TEXT("Bill"), -3 * Breath - 19 * Wind - 23 * Hit + 18 * Snap);
        M.Turn(TEXT("Train"), 14 * sin(Wingbeat - .92) - 14 * Hit + 19 * Flare, -7 * Bank, 14 * Bank);
        Pinions(M, Wingbeat, Glide);
        for (int I = 0; I < 5; ++I)
        {
            M.Turn(*FString::Printf(TEXT("Rudder%d"), I),
                   6 * sin(Time * 5.31 - I * .64) - 6 * Wind +
                       5 * Beat(T, .21 + .045 * I, .38 + .045 * I, .48 + .035 * I, .83 + .031 * I),
                   6 * sin(Time * 3.12 - I * .81) + 4 * Bank);
            M.Turn(*FString::Printf(TEXT("Flare%d"), 2 * I + 1), 22 * sin(Time * 6 - I * .67) + 11 * Flare);
        }
        for (int S : {-1, 1})
        {
            const double Claw = (S < 0 ? 1. : .78) * (Bird ? 1. : .31);
            // Sweep the knees out, then reach through the hock. Hold the
            // hooks nearly horizontal until they close around the guard.
            M.Move(Key(TEXT("Rake"), S), V(0, -17 * Claw * Hit, 0),
                   -19 + 6 * sin(Wingbeat - .21) - 9 * Wind + Claw * (35 * Hit - 11 * Recover));
            M.Turn(Key(TEXT("Hock"), S), 21 - 5 * sin(Wingbeat - .49) - 17 * Wind + Claw * 29 * Hit);
            M.Turn(Key(TEXT("Talon"), S), -17 + Claw * (-55 * Hit + 11 * Snap) + 10 * Flare);
            M.Turn(Key(TEXT("Ear"), S), 8 * sin(Time * 5 + S) + 20 * Wind - 15 * Hit);
        }
    }

    void StormCrest(Skeleton &M, double Bank) const
    {
        // The crest lays back against the current. A beat later the gills
        // flare and the heavy barbs catch up with the turn of the head.
        const double Inhale = .5 + .5 * sin(Time * 2.84 - .46);
        const double Billow = Beat(Q.HurtTime, .105, .316, .372, .641);
        const double Drag = Beat(Q.HurtTime, .181, .367, .438, .73);
        const double Release = Beat(Q.HurtTime, .372, .576, .632, .9);
        M.Turn(TEXT("Crown"), 3 * Breath - 5 * Wind + 9 * Billow - 4 * Recover, -5 * Bank);
        M.Turn(TEXT("Chin"), -4 - 6 * Inhale - 6 * Wind + 5 * Snap);
        for (int S : {-1, 1})
        {
            const double Wave = Time * 4.8 + S * .58;
            const double Open = 2 + 5 * Inhale + 5 * Billow;
            M.Turn(Key(TEXT("Gills"), S), 2 * Breath - 3 * Wind, -S * Open);
            M.Turn(Key(TEXT("Barb"), S), 5 * sin(Wave) + 7 * Wind - 11 * Drag + 4 * Release,
                   -S * (4 * Breath + 6 * Drag) + 7 * Bank);
            M.Turn(Key(TEXT("BarbTip"), S),
                   8 * sin(Wave - 1.16) - 4 * Drag + 10 * Release, -8 * Bank,
                   S * (5 * cos(Wave - .76) + 7 * Drag));
        }
    }

    void Sea(Skeleton &M)
    {
        const double T = Q.HurtTime;
        const double Bank = Beat(T, .043, .183, .21, .359) - Beat(T, .39, .59, .63, .895);
        const double Flow = sin(4.8 * Time);
        if (M.Has(TEXT("Keel")))
        {
            const FName Mesh = M.Model;
            const bool Ray = Mesh == TEXT("VelvetRay");
            Height = 10 * Flow + 25 * Q.Approach + 34 * Wind + 11 * Recover + (Ray ? 14 : 0);
            M.Move(TEXT("Body"), V(7 * Flow, 6 * Wind, 3 * Breath),
                   4 * Breath + 11 * Wind - 9 * Hit + 10 * Recover, 11 * Flow - 12 * Bank,
                   (Ray ? 26 : 18) * Bank);
            M.Turn(TEXT("Keel"), 2 * Breath - 12 * Wind + 12 * Hit + 7 * Flinch, -9 * Flow + 12 * Bank);
            M.Turn(TEXT("Head"), 4 * Breath + 14 * Wind - 9 * Snap + 6 * Flinch);
            M.Turn(TEXT("Chin"), 5 - 5 * Breath - 32 * Wind + 5 * Snap - 18 * Recover);
            M.Turn(TEXT("Lure"), -13 * Flow + 19 * Hit - 31 * Wind + 14 * Recover);
            if (M.Has(TEXT("BarbTipNear")))
                StormCrest(M, Bank);
            for (int I = 0; I < 4; ++I)
            {
                const double Wave = sin(Time * 5.1 - I * .77);
                M.Turn(*FString::Printf(TEXT("Fluke%d"), I),
                       5 * Wave + 9 * Wind -
                           8 * Beat(T, .21 + I * .037, .352 + I * .032, .41 + I * .031, .74 + I * .041),
                       15 * Wave + 8 * Bank, 5 * Breath);
            }
            for (int S : {-1, 1})
            {
                M.Turn(Key(TEXT("Fin"), S), 6 * Breath, -S * (9 * Hit - 11 * Wind),
                       S * (22 * Flow + 13 * Wind - 26 * Hit));
                M.Turn(Key(TEXT("Fan"), S), -9 * Flow, 0, S * (17 * sin(4.8 * Time - .89) - 18 * Snap));
            }
        }
        else if (M.Has(TEXT("Hood")))
        {
            Height = 6 + 4 * Breath + 27 * Q.Approach + 7 * Hit;
            M.Move(TEXT("Body"), V(4 * Flow, 11 * Wind - 7 * Hit, -8 * Wind),
                   4 * Breath + 11 * Wind - 6 * Hit, 13 * Wind - 6 * Hit, 8 * Bank);
            M.Turn(TEXT("Head"), -4 * Breath - 8 * Wind + 9 * Hit + 8 * Flinch, -8 * Bank);
            M.Turn(TEXT("Hood"), 7 * Flow - 14 * Wind + 16 * Recover, 0, 11 * Bank);
            // Each sucker chain has a phase delay. Brace the four middle
            // arms under the mantle while the forward pair lash out.
            for (int S : {-1, 1})
                for (int A = 0; A < 4; ++A)
                    for (int I = 0; I < 6; ++I)
                    {
                        const double Reach =
                            Beat(T, .15 + .031 * I, .289 + .018 * I, .4 + .016 * I, .682 + .028 * I);
                        const double Curl = sin(Time * 4.7 + S * .83 - A + I * .8);
                        const double Strength = S < 0 ? 1. : .56;
                        const double Swing[] = {21, 14, -25, -47, -41, -24};
                        const double Bend = A == 0 ? Strength * (Swing[I] * Reach + (I < 2 ? -17 : 17) * Wind)
                                            : A == 3 ? -9 * Hit + 6 * Wind
                                                     : 2 * Wind - 1.6 * Hit;
                        M.Turn(*FString::Printf(TEXT("Arm%d_%d%s"), A, I, S < 0 ? TEXT("Near") : TEXT("Far")),
                               Bend + Curl * (A == 0   ? 4.
                                              : A == 3 ? 8.
                                                       : 2.),
                               S * 6 * Curl + 4 * Bank);
                    }
        }
        else
        {
            M.Move(TEXT("Body"), V(0, 8 * Wind - 10 * Hit, 2 * Flow), 6 * Wind - 5 * Hit + 8 * Flinch,
                   13 * Bank);
            for (int N = 0; N < 3; ++N)
            {
                const FString Tag = N == 0 ? TEXT("") : N == 1 ? TEXT("Reef") : TEXT("Foam");
                const double Phase = Time * 3.16 - N * 1.59;
                const double Cue = T - .069 * N;
                // The reef head hangs low on the near side. Bank its neck up
                // as the central bite comes down so the jaw clears the path.
                const double Brace = N == 1 ? 15 * Beat(T, .22, .385, .556, .83) : 0.;
                for (int I = 0; I < 4; ++I)
                {
                    const double Lash =
                        Beat(Cue, .182 + .032 * I, .325 + .018 * I, .416 + .014 * I, .736 + .035 * I);
                    const double Bend = I < 2 ? -1 : 1;
                    M.Turn(*(Tag + FString::Printf(TEXT("Sway%d"), I)),
                           3 * sin(Phase - .6 * I) + (I == 0 ? Brace : 0.) +
                               Bend * ((N == 0 ? 21 : N == 1 ? 9 : 26) * Lash - 11 * Wind),
                           3 * Breath + 4 * Bank);
                }
                M.Turn(*(Tag + TEXT("Head")), 6 * cos(Phase) + 12 * Wind - 14 * Snap + 8 * Recover);
                M.Turn(*(Tag + TEXT("Chin")), 5 + 6 * sin(Phase) - 39 * Wind + 7 * Hit - 29 * Recover);
            }
        }
    }

    // A mercenary of the Deep. Their model rests the way they stand, with the tool on the
    // ground, so the hands stay put while the body breathes. Everything here is a departure
    // from that pose. In stage space the near hand is at -X and they look toward -Y.
    void Soldier(Skeleton &M)
    {
        Rooted = true;
        const double T0 = Q.HurtTime;
        const bool Bow = M.Has(TEXT("Bow")), Staff = M.Has(TEXT("Staff")), Orb = M.Has(TEXT("FloatFar")), Bomb = M.Has(TEXT("Spark"));
        const bool Strike = Q.Hands == Deed::Strike, Toil = Q.Hands == Deed::Toil, Cheer = Q.Hands == Deed::Cheer, Haul = Q.Hands == Deed::Haul;
        // Those with a heavy head on their tool swing it, at a guardian and at a beam. To build, everybody has one.
        const bool Hammers = !Cheer && !Haul && (Toil || (!Bow && !Staff && !Bomb));
        // A blast ends every blow. First it throws them back, then they lean into it behind an arm or a shield.
        const auto &Feel = Q.Feels;
        const double Since = Feel.Struck, Hurl = Since < 0 ? 0. : Feel.Force, Bent = FMath::Min(1.15, Hurl);
        const bool Guard = M.Has(TEXT("Guard")), Other = Feel.Kin % 2;
        // Whoever wears plate does not fold, and no two of a kind are thrown back in the same moment.
        const double Late = Other ? .13 : 0.;
        const double Reel = (Guard ? .55 : 1.) * Bent * Beat(Since, Late, .09 + Late, .16 + Late, .50 + Late), Crouch = Bent * Beat(Since, .14 + Late, .42 + Late, .85 + 2 * Late, 1.75);
        const double Hold = 1 - FMath::Min(1., Hurl) * Beat(Since, 0, .20, .9, 1.3);
        const double Heavy = Hammers ? Hold : 0.;
        const double Air = sin(Time * 1.7), Shift = sin(Time * .41), Swing = cos(Circle * Step) * Run;
        // The hammer goes up behind the shoulder and comes down in front of the feet.
        const double High = Heavy * Beat(T0, .01, .25, .275, .39), Coil = Heavy * Beat(T0, .0, .16, .22, .34);
        const double Down = Heavy * Beat(T0, .285, .385, .56, 1.02), Jolt = Heavy * Beat(T0, .37, .40, .41, .53);
        // An archer lifts the bow, draws, and lets go. A thrower reaches back and follows through.
        const double Aim = Bow && Strike ? Hold * Beat(T0, .02, .30, .86, 1.24) : 0., Draw = Bow && Strike ? Beat(T0, .30, .62, .70, .725) : 0.;
        const double Loose2 = Bow && Strike ? Beat(T0, .70, .74, .90, 1.2) : 0.;
        const double Back = Bomb && Strike ? Hold * Beat(T0, .06, .34, .40, .52) : 0., Lob = Bomb && Strike ? Hold * Beat(T0, .42, .54, .70, 1.12) : 0.;
        // A caster gathers with the staff up and then thrusts it at the thing.
        const double Lift = Staff && Strike ? Hold * Beat(T0, .02, .34, .44, .58) : 0.;
        const double Push = Staff && Strike ? Hold * Beat(T0, .46, .58, .80, 1.22) : 0.;
        const double Up = Cheer ? Hold * Beat(T0, .0, .26, 1.05, 1.5) : 0., Shake = Up * sin(T0 * 15);
        // Whoever came home hurt leans on what they carry, breathes hard and holds their side.
        const double Worn = Q.Hands == Deed::Weary ? Q.Worn : 0., Gasp = Worn * sin(Time * 2.3);
        // Whoever cannot stand is down on one knee. The hip sinks until that knee is on the ground.
        const double Knee = Worn * Q.Kneel;
        const double Thigh = (M.At(TEXT("LegFarShin"), true) - M.At(TEXT("LegFar"), true)).Size(), Shank = (M.At(TEXT("LegFarFoot"), true) - M.At(TEXT("LegFarShin"), true)).Size();
        const double Sunk = Knee * FMath::Max(0., M.At(TEXT("LegFar"), true).Z - Thigh - 7);
        const double Twist = 24 * Aim - 20 * Back + 26 * Lob + 9 * Lift - 17 * Push + (Other ? -10 : 15) * Crouch;
        const double Shade = FMath::Min(1., Feel.Shade + Crouch);
        // Nobody only stands there. Every few seconds they do some small thing, each at another moment.
        double Muse = 0, Arch = 0, Sag = 0, Heaven = 0, Chat = 0;
        if (Q.Idle > 0)
        {
            constexpr double Round = 7.4;
            const double Lap = floor(Time / Round), Dice = FMath::Frac(FMath::Abs(sin(Lap * 12.9898 + Q.Phase * 78.233)) * 43758.5453);
            (Dice < .24 ? Muse : Dice < .42 ? Arch : Dice < .64 ? Sag : Dice < .80 ? Heaven : Chat) = Beat(Time - Lap * Round, .5, 1.5, 4.6, 6.2) * (1 - Shade) * Q.Idle;
        }
        const double Gaze = FMath::Clamp(Feel.Gaze + .62 * Heaven, -1., 1.), Side = FMath::Fmod(FMath::Abs(Q.Phase), 2.) < 1 ? 1. : -1.;
        // A case or a bomb in the far hand. It stays below the shoulder: any higher, the arm would go up through the cape.
        const bool Burden = !Guard && !Orb && !Bow && M.Has(TEXT("Carry"));
        // On guard the knees are bent, the weapon is off the ground and the other hand is up. A blow begins and ends in it.
        const double Set = Feel.Ready * Hold * (1 - FMath::Min(1., High + Coil + Down + Aim + Back + Lob + Lift + Push + Shade)), Bounce = Set * sin(Time * 3.7);
        M.Move(TEXT("Body"),
               V(1.3 * Shift + 5 * Side * Sag, 10 * Reel - 3 * Crouch - 2 * Arch + .5 * Air + 5 * Coil - 11 * Down + 4 * Back - 8 * Lob - 7 * Push,
                 .45 * Air - 2.5 * Coil - 9 * Down + 1.6 * Run * sin(2 * Circle * Step) - 1.5 * Run - 3 * Back - 4 * Lob + 1.5 * Lift - 5 * Push + 2.5 * FMath::Abs(Shake) - 2 * Aim - Worn * 4 * (1 - Knee) + .7 * Gasp - Sunk - 5 * Reel - 13 * Crouch - 3 * Feel.Shade - Feel.Jar - 1.5 * Sag + 1.2 * Arch - (Other ? 2 : 5) * Set + 1.3 * Bounce),
               13 * Reel - 9 * Crouch + 2 * Gaze - .4 * Feel.Jar + 3 * Arch + 6 * Coil - 13 * Down - 4 * Run + 5 * Back - 9 * Lob + 3 * Lift - 8 * Push + 3 * Up + (Haul ? 3. : 0.) - 6 * Worn - 7 * Knee + (Other ? 2 : -4) * Set,
               1.6 * Shift + (Other ? -11 : 7) * Set + 13 * Coil - 15 * Down - 5 * Swing + Twist + 9 * Side * Sag + 5 * Side * Chat, .5 * Shift - 2.6 * Side * Sag);
        const double Upright = 9 * Reel - 7 * Crouch + 6 * Gaze - .3 * Feel.Jar + 9 * Arch - 2 * Muse + .9 * Air + 5 * Coil - 12 * Down + 2 * Jolt + 4 * Back - 8 * Lob + 5 * Lift - 7 * Push + 6 * Up - 9 * Worn - 5 * Knee + 2.2 * Gasp;
        M.Turn(TEXT("Chest"), Upright,
               9 * Coil - 12 * Down + 9 * Swing + .8 * Twist, -.4 * Shift + 2 * Shake - 3 * Worn + 3.4 * Side * Sag);
        // Eyes and head look about, and settle on the work when there is some.
        const double Busy = FMath::Max3(FMath::Max3(Coil, Down, Run), FMath::Max3(Aim, Back, Lob), FMath::Max3(Lift, Push, Up));
        const double Calm = (1 - FMath::Min(1., Busy)) * (1 - FMath::Min(1., FMath::Max3(Shade + Reel, FMath::Abs(Feel.Aside) / 20, .7 * FMath::Abs(Gaze) + Muse)));
        const double Look = FMath::Clamp(1.9 * sin(Time * .37) + 1.1 * sin(Time * .83 + 1.2), -1., 1.) * Calm;
        M.Turn(TEXT("Head"), 12 * Reel - 11 * Crouch - 5 * Feel.Shade + 21 * Gaze - .6 * Feel.Jar + 6 * Arch - 6 * Muse + 3 * Chat * sin(Time * 3.1) - .6 * Air - 7 * Coil + 14 * Down + 3 * Run + 1.5 * sin(Time * .61) * Calm + 10 * Lob - 5 * Lift + 11 * Push - 4 * Up - 5 * Worn - 1.5 * Gasp,
               11 * (1 - .6 * Worn) * Look - 18 * Coil + 22 * Down - 4 * Swing - 1.75 * Twist + Feel.Aside * (1 - .7 * Shade) + 30 * Side * Chat + 8 * Side * Muse);
        const double Lid = FMath::Fmod(Time, 4.7), Shut = FMath::Max3(Beat(Lid, 0., .055, .08, .19), FMath::Max(.8 * Jolt, .75 * Shade), .38 * Worn);
        M.Move(TEXT("Blink"), V(0, -.11, -1.18) * Shut);
        M.Move(TEXT("Focus"), V(.17 * Look * (1 - Shut), 0, 0));
        auto Rest = [&](int S) { return M.At(Key(TEXT("Hand"), S), true); };
        const V Face = M.At(TEXT("Head"));
        for (int S : {-1, 1})
        {
            const FName Hand = Key(TEXT("Hand"), S);
            const int Arm = M.Index(Key(TEXT("Bicep"), S)), Elbow = M.Index(Key(TEXT("Elbow"), S)), Fist = M.Index(Hand);
            const double Loose = 1.6 * sin(Time * 1.3 + S) + 7 * Run * sin(2 * Circle * Step + S);
            const double Flap = Feel.Gust * (1 + .22 * sin(Time * 9.3 + S) + .10 * sin(Time * 15.7));
            const double Hem = -17 * Flap - 12 * Reel + Loose + 7 * Coil - 9 * Down - 7 * Run + 8 * Swing * S - 6 * Lob - 6 * Push;
            M.Turn(Key(TEXT("Coat"), S), Hem);
            // The cape hangs behind the coat, also when the coat swings back or the shoulders lean back.
            M.Turn(Key(TEXT("Cape"), S), FMath::Min(-36 * Flap - 26 * Reel - .8 * Loose - 7 * Run + 8 * Coil - 13 * Down - 3 - 8 * Lob - 9 * Push, .6 * Hem - 3) - FMath::Max(0., Upright) - 3 * Set, 1.2 * Shift);
            // From the place where the hand rests, by a weight, to a place in front of the body.
            const V From = Rest(S);
            auto To = [&](double X, double Y, double Z, double Weight) { return (V(X, Y, Z) - From) * Weight; };
            V Go;
            double Toe, Turn;
            if (S < 0)
            {
                Go = V(3 * High + 14 * Down, 3 * Run + 9 * Swing + 11 * High - 32 * Down, 11 * Run + 58 * High - 16 * Down) +
                     To(-16, -55, 145, Aim) + V(6 * Lift + 14 * Push, -10 * Lift - 26 * Push, 23 * Lift + 6 * Push) + V(-5 * Lob, 13 * Lob, -4 * Lob) +
                     V(-3 * Up, -7 * Up, (Staff ? 27 : 52) * Up + 5 * Shake) + V(-9, 7, 10) * Reel;
                Go += Bow ? To(-16, -55, 145, .42 * Set) : Staff ? V(3, -13, 9 + 1.5 * Bounce) * Set
                      // The first holds the hammer low and ready. The second has it over the shoulder.
                      : Other ? V(1, 5, 41 + 1.5 * Bounce) * Set
                              : V(2, -9, 25 + 2 * Bounce) * Set;
                Toe = (Bow ? 0. : Staff ? 9. : Other ? 158. : 66.) * Set - 27 * Run + 194 * High + 37 * Down - 7 * Lift + 44 * Push + (Cheer && !Staff && !Bow ? 150 * Up : 0.);
                Turn = 14 * High - 9 * Down + 33 * Aim + (Bow ? 14 : 0) * Set;
            }
            else
            {
                Go = V(-9 * Coil - 6 * Down, -4 * Run - 5 * Swing - 7 * Coil + 6 * Down, 10 * Run + 13 * Coil + 7 * Down) +
                     To(-11 + 9 * Draw, -37 + 31 * Draw, 141 + 3 * Draw, Aim * (1 - Loose2)) + To(27, 9, 152, Loose2) +
                     To(33, 23, 158, Back) + To(4, -52, 146, Lob) + To(12, -47, (Burden ? 118 : 140) + 6 * sin(4 * T0), Lift * .5) + To(6, -53, Burden ? 126 : 146, Push) +
                     (Burden ? V(-6, -15, 17 + 2 * Shake) * Up : To(27, -16, 187 + 5 * Shake, Up)) +
                     To(7, -21, 106 + Gasp - Sunk, M.Has(TEXT("Guard")) || Orb ? 0. : Worn) + V(0, 0, M.Has(TEXT("Guard")) || Orb ? -.6 * Sunk : 0.);
                // Before the eyes goes the shield, or a flat hand.
                const V Cover = Burden ? From + V(-13, -25, 23) : Face + (Guard ? V(2, -34, -20) : Orb ? V(7, -37, -4) : V(-5, -27, 13));
                Go += Guard ? ((Cover - From) * (Other ? .20 : .46) + V(Other ? 11 : 0, 0, 0)) * Set : Bow ? To(-11, -37, 141, .42 * Set) : Bomb ? To(30, 2, 142, .5 * Set) : Burden ? V(6, -13, 9 + 1.5 * Bounce) * Set : To(9, -46, 134 + 2 * Bounce, .62 * Set);
                Go += (Cover - From) * (Guard && Other ? .74 : 1.) * Shade + V(17, -6, 26) * Reel * (1 - Shade);
                if (!Guard && !Orb && !Bow && !Burden)
                    Go += (Face + V(-1, -19, -13) - From) * Muse;
                else
                    Go += V(-3, -8, 11) * Muse;
                Toe = 34 * Set * (Guard || Bomb || Burden ? 0. : 1.) + 60 * Shade * (Guard || Burden ? 0. : 1.) + 70 * Muse * (Guard || Orb || Bow || Burden ? 0. : 1.) + 5 * Run + 73 * Aim * (1 - Loose2) - 35 * Back + 55 * Lob + (Burden ? 0 : 60) * (Lift * .5 + Push) - 160 * Up * (Burden || Orb ? 0. : .2);
                Turn = -9 * Coil;
            }
            if (Haul)
            {
                // Both arms under a crate, and lower in wide sleeves, which would come through the cape.
                Go = To(S * 21, Orb ? -33 : -37, (Orb ? 100 : 108) + 1.2 * sin(2 * Circle * Step), 1);
                Toe = 60, Turn = -S * 24.;
            }
            M.Reach(Arm, Elbow, Fist, Go, Toe, Turn);
            const FString Leg = Key(TEXT("Leg"), S).ToString();
            if (Knee > 0)
            {
                // The near foot stands flat in front. The far shin lies behind, on its toes.
                const V Hip = M.At(*Leg, true), Foot = M.At(*(Leg + TEXT("Foot")), true);
                const V Goal = S < 0 ? V(Foot.X, Hip.Y - .94 * Thigh, Foot.Z) : V(Foot.X, Hip.Y + .95 * Shank, 14);
                M.Limb(Leg, (Goal - Foot) * Knee, S < 0 ? 0 : -62 * Knee);
            }
            else if (Hurl > .5 && Since < 1.8)
            {
                // The far foot catches them and stays behind them as a prop. The near one follows.
                const double Way = Thrown(100, Hurl), Went = S < 0 ? Ease(Since, .20, .44) : Ease(Since, .02, .22), Prop = S < 0 ? 0. : Ease(Since, .02, .22) - Ease(Since, 1.35, 1.7);
                const double Air2 = 10 * sin(UE_DOUBLE_PI * Went) + (S < 0 ? 0. : 6 * Beat(Since, 1.35, 1.52, 1.53, 1.7));
                M.Limb(Leg, V(0, (Way * Went - Thrown(Since, Hurl)) / Q.Size + 15 * Prop, Air2), -9 * sin(UE_DOUBLE_PI * Went));
            }
            else
                StepLeg(M, Leg, S < 0 ? 0 : .5, 17, 21, 0, 7 * Feel.Shuffle * FMath::Max(0., sin(Time * 11 + (S < 0 ? 0. : UE_DOUBLE_PI))));
        }
        if (Haul || Toil)
        {
            // Their own things wait somewhere else meanwhile. Only a hammer is good for both.
            for (const TCHAR *Thing : {TEXT("Guard"), TEXT("Carry")})
                M.Grow(Thing, 0);
            for (const TCHAR *Thing : {TEXT("Tool"), TEXT("Maul")})
                if (Haul || Bow || Staff)
                    M.Grow(Thing, 0);
        }
        else if (Bow && Strike)
        {
            // The nock comes to the string, the string goes back with it, and then the arrow is gone.
            const double Nocked = Aim * (1 - Loose2), Away = T0 < 1.1 ? Ease(T0, .70, .86) : 0., Gone = T0 < 1.1 ? Loose2 : 0.;
            M.Move(TEXT("Carry"), (V(-1.4, -36, 149.4) - M.At(TEXT("Carry"))) * Gone + V(0, -22 * Nocked - 760 * Away, 0), 73 * Aim * Gone);
            M.Grow(TEXT("Carry"), T0 > .86 ? Ease(T0, 1.16, 1.3) : 1.);
            const double Taut = Draw * Aim;
            M.Move(TEXT("String"), (M.At(TEXT("HandFar")) + V(0, -7, 4) - M.At(TEXT("String"))) * Taut + V(0, 1.6 * sin(T0 * 90) * Beat(T0, .70, .73, .74, 1.), 0));
        }
        else if (Bomb && Strike)
        {
            const double Fly = T0 < 1.1 ? FMath::Clamp((T0 - .50) / .42, 0., 1.) : 0.;
            M.Move(TEXT("Carry"), V(0, -330 * Fly, 46 * Fly * (1 - Fly) * 4 - 90 * Fly * Fly), 640 * Fly);
            M.Grow(TEXT("Carry"), T0 > .92 ? Ease(T0, 1.2, 1.36) : 1.);
        }
        // What floats, hangs or burns never holds still.
        const double Heart = 1 + .30 * Lift + .45 * Push;
        M.Move(TEXT("FloatNear"), V(0, 0, 1.1 * sin(Time * 1.9)), 0, Time * 24);
        M.Grow(TEXT("FloatNear"), Heart);
        const double Shot = Orb && Strike && T0 < 1.0 ? FMath::Clamp((T0 - .55) / .30, 0., 1.) : 0.;
        M.Move(TEXT("FloatFar"), V(0, -420 * Shot, 1.8 * sin(Time * 1.5 + 1) + 5 * Lift - 24 * Shot), 0, Time * 47 + 300 * Lift);
        M.Grow(TEXT("FloatFar"), Orb && Strike && T0 >= .85 ? Ease(T0, 1.05, 1.5) : 1 + .35 * Lift);
        M.Turn(TEXT("Sway"), 5 * sin(Time * 2.3) + 9 * Run * sin(2 * Circle * Step) - 16 * Lift + 25 * Push, 6 * sin(Time * .7), 4 * sin(Time * 1.7));
        M.Turn(TEXT("Spark"), 0, Time * 510);
        M.Grow(TEXT("Spark"), 1 + .30 * sin(Time * 31) + .22 * sin(Time * 47 + 2));
    }

    void Fighter(Skeleton &M)
    {
        const bool Pike = M.Has(TEXT("Pike")), Hammer = M.Has(TEXT("Maul"));
        const bool Sword = M.Has(TEXT("Cutlass")), Magic = M.Has(TEXT("Channel"));
        const bool Punch = !Pike && !Hammer && !Sword && !Magic;
        const bool Winged = M.Has(TEXT("FlightNear"));
        const bool Flying = Winged && !Grounded, Slither = M.Has(TEXT("Snake0"));
        const bool Hover = M.Has(TEXT("Robe"));
        const double T0 = Q.HurtTime;
        if (Hover)
            Offset -= (Magic ? 46 : 25) * Beat(Q.HitTime, .05, .338, .387, .69);
        const double Swing = cos(Circle * Step) * Run;
        const double Plant = Beat(T0, .133, .306, .526, .777);
        const double Settle = Beat(T0, .269, .43, .51, Hammer ? .88 : .74);
        const double Draw = Beat(T0, .032, .182, .22, .348);
        const double Attack = Beat(T0, .188, .36, .43, .751);
        const double High = Beat(T0, .088, .204, .258, .384);
        const double Chop = Beat(T0, .247, .395, .448, Hammer ? .76 : .626);
        const double Trail = Beat(T0, .373, .516, .545, .768);
        const double Lean = 7 * Draw - (Hammer ? 15 : Punch ? 13 : 10) * Attack + 8 * Flinch;
        const double Yaw = 15 * Draw - 19 * Plant + 6 * Trail;
        const double Bob = (Hover ? 5 : 1.7) * Breath + 3 * Run * sin(2 * Circle * Step);
        Height = (Flying ? 12 * sin(6 * Time) + 34 * Wind - 16 * Snap + 25 * Recover : 0.) +
                 (Hover ? 13 + 5 * sin(4 * Time) + 21 * Wind + 10 * Hit + 11 * Recover : 0.);
        M.Move(TEXT("Body"),
               V(6 * Draw - 6 * Attack, 10 * Draw - 13 * Plant + 4 * Flinch,
                 Bob - 10 * Draw - 12 * Settle + 5 * High - 8 * Flinch),
               Lean * .4, Yaw - 6 * Swing, 4 * Plant - 4 * Draw + 3 * Swing);
        M.Turn(TEXT("Chest"), Lean * .6 - 6 * Trail + Breath, 15 * Draw - 11 * Chop + 13 * Swing,
               3 * Wind - 9 * Snap - 3 * Breath);
        M.Turn(TEXT("Head"), -.56 * Lean - 4 * Breath - 9 * Recover + 7 * Flinch,
               -Yaw - 7 * Swing - 10 + 7 * Hit);
        M.Turn(TEXT("Jaw"), -6 + 3 * Breath - 21 * Wind - 12 * Hit + 7 * Snap);
        M.Turn(TEXT("Robe"), -2 * Breath - 8 * Wind - 8 * Hit - 4 * Recover, 5 * Swing);
        M.Turn(TEXT("Gem"), 19 * sin(4.2 * Time), 42 * Time);
        M.Turn(TEXT("Other"), -7 * Breath + 9 * Hit, -Yaw + 5 * Swing);
        M.Turn(TEXT("Circlet"), 4 * Breath + 6 * Hit, -Yaw * .41);
        if (M.Has(TEXT("Silk0Near")))
            for (int S : {-1, 1})
                for (int J = 0; J < 4; ++J)
                    M.Turn(*FString::Printf(TEXT("Silk%d%s"), J, S < 0 ? TEXT("Near") : TEXT("Far")),
                           9 * sin(4 * Time - J * .53 + S) + 13 * Draw - 14 * Attack - 6 * Run, 9 * Chop * S);
        if (Winged)
            Pinions(M, Time * (Flying ? 11. : 6.), .76 * Hit);
        if (Slither)
            for (int I = 0; I < 7; ++I)
            {
                // The body can lunge without pushing the lower coils through
                // the road. Ease the curve down to the supporting segments.
                FName Bone(*FString::Printf(TEXT("Snake%d"), I));
                M.Turn(Bone, (I == 0 ? -Lean * .39 : 1.5 * sin(4 * Time - I)),
                       (8 + 10 * Run) * sin(4 * Time - I * .69) + (I == 0 ? -Yaw : 2.) * Plant);
                const double Weight = I == 0 ? 0 : I == 1 ? .45 : 1.;
                const double Floor = M.At(Bone, true).Z + 2 + (I >= 5 ? 3 * sin(4 * Time - I) : 0);
                M.Move(Bone, V(0, 0, (Floor - M.At(Bone).Z) * Weight));
            }

        for (int S : {-1, 1})
        {
            const bool Lead = S < 0;
            const FName Hand = Key(TEXT("Hand"), S);
            const int Arm = M.Index(Key(TEXT("Bicep"), S));
            const int Elbow = M.Index(Key(TEXT("Elbow"), S));
            const int Fist = M.Index(Hand);
            M.Turn(Key(TEXT("Coat"), S), 9 * sin(Time * 4 + S) + 13 * Plant + 12 * Swing * S, -S * 12 * Wind);
            M.Turn(Key(TEXT("Cape"), S), 5 * sin(4 * Time + S * .7) - 23 * Attack - 12 * Run + 6 * Wind,
                   -Yaw * .6);
            V Target(3 * S * Breath, 6 * Breath + 24 * Swing * S, Bob + 3 * Breath - 4 * Flinch);
            double Blade = Lead ? (Pike ? -43 : Magic ? -28 : Hammer ? -56 : -37) : -9;
            double Axis = Lead ? -9. : 9.;
            if (!Lead)
            {
                Target += V(0, -28 * Wind + 32 * Attack, 14 + 9 * Draw - 22 * Hit);
                Blade += 20 * Wind - 23 * Hit;
            }
            else if (Pike)
            {
                Target += V(0, 46 * Draw - 52 * Hit + 13 * Trail, 17 + 6 * Wind - 11 * Hit);
                Blade += 12 * (1 - Draw) * (1 - Attack) - 24 * Draw - 48 * Attack + 19 * Trail;
            }
            else if (Magic)
            {
                Target += V(0, 10 * Draw - 15 * Hit, 3 + 38 * High + 11 * Hit);
                Blade += 19 * Wind - 29 * Attack + 3 * Breath;
                Axis += 13 * Wind + 11 * Snap;
            }
            else if (Punch)
            {
                Target += V(0, 49 * Draw - 71 * Hit - 9 * Recover, 19 + 33 * High + 7 * Hit - 12 * Recover);
                Blade += 32 * Wind - 11 * Snap;
            }
            else
            {
                // Pull the weight up and away from the head, plant the
                // front foot, turn the hips, then let the edge overtake.
                Target += V(-16 * High + 18 * Trail, 26 * High - 38 * Attack + 18 * Trail,
                            Hammer ? -8 + 92 * High + 41 * Attack - 19 * Trail
                                   : 7 + 63 * High + 13 * Snap - 21 * Trail);
                Blade += (Hammer ? 103 : 76) * High - (Hammer ? 33 : 65) * Chop - (Hammer ? 17 : 26) * Trail +
                         3 * Breath;
                // At rest the far weapon needs a separate silhouette from
                // a short blade held in the foreground. Return to the exact
                // authored arc by the top of the windup, well before contact.
                const double Guard = 1. - Beat(T0, 0., .172, .715, .99);
                // Giant helms project further forward above the raised
                // hand. Open that guard just enough to see the eye slit.
                // Use the unscaled rest pose so boss variants inherit it.
                const double Neck = M.At(TEXT("Head"), true).Z - M.At(TEXT("Chest"), true).Z;
                const double Giant = FMath::SmoothStep(40., 51., Neck);
                if (Hammer)
                {
                    // Counter the inward part of the idle breath at the
                    // wrist. A broad hammer face can otherwise eclipse
                    // the eye even when the shaft clears the visor.
                    Blade += Guard * (19. - 9. * Giant - 2. * Breath);
                    Target.Y += Guard * (3. - 3. * Giant - 5. * Breath);
                    Target.Z += Guard * (37. - 17. * Giant);
                }
                else
                {
                    // Let the guard rise with the chest without sweeping
                    // the steel across the eye on each inhale. Give the
                    // two broad giant cleavers extra room at the cheek.
                    Blade += Guard * (14. - 10. * Giant - 2.5 * Breath);
                    Target.Y += Guard * (5. - 10. * Giant - 5. * Breath);
                    Target.Z += Guard * (-3. + 3. * Giant);
                }
                Axis += -23 * Draw + 16 * Snap + 27 * Trail;
            }
            Target.Y += 11 * Flinch - 9 * Plant;
            M.Reach(Arm, Elbow, Fist, Target, Blade + 12 * Swing, Axis);
        }
        if (M.Has(TEXT("LegNearFoot")))
        {
            for (int S : {-1, 1})
            {
                const FString Leg = Key(TEXT("Leg"), S).ToString();
                if (Flying)
                {
                    M.Turn(*Leg, -21 + 14 * Breath + 44 * Hit);
                    M.Turn(*(Leg + TEXT("Shin")), -20 + 11 * Wind + 5 * Breath);
                }
                else
                    Bound(M, Leg, S < 0 ? .0 : .5, S < 0, 23, S < 0 ? 6 * High : 8 * Attack,
                          S < 0 ? -17 * Plant : 8 * Plant);
            }
        }
    }

    void Elder(Skeleton &M)
    {
        const bool Tree = M.Has(TEXT("Bough")), Gear = M.Has(TEXT("Pulley"));
        const double T0 = Q.HurtTime, StepSwing = Run * sin(Circle * Step);
        const double Lift = Beat(T0, .026, .171, .218, .355);
        const double Hook = Beat(T0, .164, .298, .332, .451);
        const double Sink = Beat(T0, .293, .396, .471, .721);
        const double Twist = 17 * Wind - 14 * Hit - 9 * Recover;
        const double Heave = Beat(T0, .357, .489, .509, .81);
        const double Back = 7 * Wind - 9 * Hit - 4 * Recover + 8 * Flinch;
        const double Weight =
            3 * Breath - 10 * Lift + 8 * Hook - 14 * Sink - 8 * Flinch + 6 * Run * sin(2 * Circle * Step);
        M.Move(TEXT("Body"), V(0, 4 * Wind - 9 * Hit, Weight), Back * .43, Twist * .56 - 5 * StepSwing,
               -2 * StepSwing - 4 * Wind + 3 * Snap);
        M.Turn(TEXT("Heart"), Back * .57 + 2 * Breath - 4 * Sink, Twist * .77 + 10 * StepSwing,
               6 * Wind - 7 * Sink);
        M.Turn(TEXT("Head"), -Back * .52 - 4 * Breath - 5 * Heave - 11 * Lift,
               -Twist - 7 * StepSwing + 7 * Flinch);
        M.Turn(TEXT("Jaw"), -2 - 3 * Breath - 16 * Lift - 26 * Hook - 15 * Hit);
        M.Turn(TEXT("Mirror"), 46 * Time + 84 * Ease(T0, 0, .514));
        for (int S : {-1, 1})
        {
            bool Leading = S < 0;
            M.Turn(Key(TEXT("Crown"), S), 5 * sin(Time * 3.4 + S) + 8 * Hook - 12 * Heave, S * 9 * Wind);
            M.Turn(Key(TEXT("Branch"), S), 8 * sin(Time * 3.9 + S) + 19 * Lift - 13 * Snap, S * 14 * Sink);
            const V Hand(3 * S * Breath, 21 * S * StepSwing - 4 * Breath, 6 + 3 * Breath + 6 * Run);
            V Grip = Hand;
            double Wrist = 3 * Breath;
            if (Leading)
            {
                // An elder brings the fork of a root overhead. Metal and
                // stone wind up at the hip and release up through the ribs.
                if (Tree)
                {
                    Grip += V(-33 * Lift - 11 * Hit, 37 * Lift - 51 * Hook - 70 * Hit + 36 * Heave,
                              157 * Lift + 65 * Hook + 50 * Snap - 7 * Heave);
                    Wrist += 66 * Lift + 16 * Hook + 8 * Snap - 37 * Heave;
                }
                else
                {
                    Grip += V(-29 * Wind + 15 * Hit, 54 * Wind - 66 * Hit,
                              6 * Wind + (Gear ? 48 : 39) * Hit + 16 * Hook);
                    Wrist += -19 * Wind + 36 * Hit + 26 * Heave;
                }
            }
            else
            {
                Grip += V(0, -38 * Lift + 42 * Hit, 32 + 42 * Lift - 24 * Hit);
                Wrist += 14 + 28 * Wind - 12 * Sink;
            }
            Grip += V(0, 16 * Flinch, 8 * Flinch);
            M.Reach(M.Index(Key(TEXT("Arm"), S)), M.Index(Key(TEXT("Crook"), S)),
                    M.Index(Key(TEXT("Knuckle"), S)), Grip, Wrist, -S * 8 + S * 9 * Lift);
            for (int I = 0; I < 3; ++I)
                M.Turn(*FString::Printf(TEXT("Finger%d%s"), I, Leading ? TEXT("Near") : TEXT("Far")),
                       (Tree ? 14 : 6) * sin(Time * 3 + I * .93) + 18 * Wind - (Tree ? 32 : 13) * Sink);
            Bound(M, Key(TEXT("Leg"), S).ToString(), Leading ? 0. : .5, Leading, 20,
                  Leading ? 13 * Lift : 12 * Hook, Leading ? -13 * Sink : 8 * Hit);
        }
    }

    void Tempest(Skeleton &M)
    {
        const bool Air = Art == Casting::Wind;
        const bool Blaze = Art == Casting::Cinder;
        const bool Shards = Art == Casting::Prism;
        const bool Shock = Art == Casting::Lightning;
        const double Pulse = Beat(Q.HurtTime, .03, .175, .205, .336);
        const double Curl = Beat(Q.HurtTime, .23, .39, .532, .826);
        // A fireball comes up from underneath, a prism splits vertically and
        // the wind crosses the body. All three spells use the original contact
        // time. The slower shoulder and eddy beats trail the release.
        const double T0 = Q.HurtTime;
        const double Scoop = Beat(T0, .111, .239, .254, .382);
        const double Cast = Beat(T0, .219, Rowan::Contact, .409, .664);
        const double Sweep = Beat(T0, .307, .458, .493, .696);
        const double Return = Beat(T0, .474, .635, .657, .92);
        double Lift = 17 * Pulse - 4 * Hit + 12 * Recover;
        double Turn = 21 * Wind - 14 * Hit - 15 * Recover;
        double Bend = 8 * Wind - 12 * Hit - 6 * Recover;
        double Bank = 9 * Wind - 12 * Hit;
        if (Blaze)
        {
            Lift = -21 * Scoop + 22 * Sweep - 6 * Return;
            Bend = -18 * Pulse + 14 * Cast - 9 * Return;
            Turn = 27 * Wind - 22 * Cast + 8 * Return;
        }
        else if (Shards)
        {
            Lift = 26 * Pulse + 8 * Cast - 10 * Sweep;
            Bend = 12 * Wind - 16 * Cast + 7 * Return;
            Turn = -17 * Pulse + 15 * Curl - 8 * Return;
            Bank = -8 * Wind + 13 * Cast;
        }
        else if (Air)
        {
            Lift = 31 * Pulse - 17 * Cast + 12 * Return;
            Turn = 54 * Wind - 34 * Sweep + 13 * Return;
            Bend = 18 * Wind - 18 * Curl + 6 * Return;
            Bank = 19 * Wind - 24 * Sweep + 9 * Return;
        }
        else if (Shock)
        {
            Lift = 31 * Pulse + 12 * Hit - 8 * Sweep;
            Bend = 23 * Wind - 19 * Cast + 5 * Return;
        }
        const double Rise = 8 * sin(3.7 * Time) + Lift + 25 * Run;
        const double Lean = 3 * Breath + Bend + 7 * Flinch;
        Height = Rise;
        M.Move(TEXT("Body"), V(0, 5 * Breath - 11 * Hit, 3 * Breath - 5 * Flinch), Lean * .4, Turn * .49);
        M.Turn(TEXT("Vortex"), Lean * .56, Turn * .61, Bank);
        M.Turn(TEXT("Head"), -Lean * .62 - 8 * Pulse + 14 * Flinch, -Turn - 9 * Breath + 7 * Flinch, -.51 * Bank);
        // It roars with the blow, and when it is hurt.
        M.Turn(TEXT("Jaw"), 3 - 3 * Breath - 24 * Pulse - 18 * Flinch);
        for (int J = 0; J < 4; ++J)
        {
            const double Wave = sin(4.83 * Time - 1.17 * J);
            const double Spin = Time * (119 + J * 28) + 97 * Ease(Q.HurtTime, .058, .652);
            const FName Band(*FString::Printf(TEXT("Whirl%d"), J));
            M.Move(Band, V(Wave * (4 + 2 * J), 2.2 * J * Breath + 11 * J * Hit, -Rise * .167 * J + 3 * Wave),
                   Wave * 6 - Lean * .48, Spin, 7 * cos(Time * 3.51 - J));
            for (int S : {-1, 1})
            {
                const double Lag = J * .041 + (S < 0 ? .0 : .067);
                const double Flutter = Beat(T0 - Lag, .179, .357, .4, .718);
                const double Fan = (Air ? 41. : Shards ? 25. : 18.) * Flutter;
                M.Turn(*FString::Printf(TEXT("Smoke%d%s"), J, S < 0 ? TEXT("Near") : TEXT("Far")),
                       11 * sin(Time * 5 + J + S) + 18 * Wind - 14 * Curl + (J - 1.5) * Fan * .47 - 18 * Aftershock(.031 + Lag),
                       S * (17 * Pulse - 12 * Hit + Fan));
            }
        }
        for (int S : {-1, 1})
        {
            const bool Lead = S < 0;
            V Shift(0, 3 * Breath, 7 * sin(Time * 3.9 + S) - 7 * Flinch);
            double Wrist = 16 + 31 * Wind - (Lead ? 32 : 51) * Hit;
            if (Blaze)
            {
                // Scoop the ember with a bent elbow, throw upwards past the
                // other palm and let the bracelet settle after the shoulders.
                Shift += Lead ? V(-9 * Scoop, 32 * Pulse - 19 * Cast + 15 * Return,
                                  7 - 23 * Scoop + 39 * Cast + 29 * Sweep)
                              : V(-17 * Pulse, -18 * Pulse + 71 * Cast, 25 + 46 * Pulse - 27 * Cast);
                Wrist = Lead ? 16 - 51 * Scoop + 29 * Cast + 18 * Sweep : 16 + 41 * Pulse - 27 * Hit;
            }
            else if (Shards)
            {
                // Separate the palms like the two halves of a crystal.
                Shift += Lead ? V(-8 * Pulse, -21 * Wind + 4 * Cast, 7 + 9 * Pulse - 21 * Cast + 24 * Return)
                              : V(-24 * Pulse, -8 * Pulse + 45 * Cast, 25 - 14 * Wind + 88 * Cast + 14 * Sweep);
                Wrist = Lead ? 16 + 19 * Wind - 54 * Cast : 16 - 27 * Pulse + 56 * Curl;
            }
            else if (Air)
            {
                // Sweep across the front of the vortex and carry on past
                // the target. Keep the opposite arm high as a counterweight.
                Shift += Lead ? V(-8 * Scoop, -37 * Wind - 39 * Cast + 42 * Sweep,
                                  7 + 61 * Pulse + 3 * Cast - 22 * Sweep)
                              : V(-22 * Pulse, -21 * Wind + 77 * Cast - 16 * Return,
                                  25 - 37 * Wind + 42 * Cast + 21 * Sweep);
                Wrist = Lead ? 16 + 41 * Pulse - 67 * Sweep : 16 - 51 * Pulse + 61 * Cast;
            }
            else
            {
                Shift += Lead ? V(21 * Pulse + 7 * Hit, 36 * Pulse - 46 * Hit, 7 + 62 * Pulse + 26 * Curl)
                              : V(-51 * Pulse, -11 * Pulse + 61 * Curl, 25 + 31 * Pulse - 27 * Hit);
                if (Shock)
                    Shift += V(0, 35 * Wind + 19 * Cast, -11 * Hit + 58 * Pulse);
            }
            Shift += V(0, Lead ? 24 : 12, Lead ? 12 : -9) * Flinch;
            Wrist -= 22 * Aftershock(.041);
            M.Reach(M.Index(Key(TEXT("Gust"), S)), M.Index(Key(TEXT("Brace"), S)),
                    M.Index(Key(TEXT("Palm"), S)), Shift, Wrist, S * (11 - 19 * Pulse + 8 * Curl));
            for (int I = 0; I < 4; ++I)
                M.Turn(*FString::Printf(TEXT("Claw%d%s"), I, Lead ? TEXT("Near") : TEXT("Far")),
                       6 * sin(3 * Time + I) + 24 * Wind - 31 * Hit);
        }
    }

    void Nightmare(Skeleton &M)
    {
        const bool Hooks = M.Has(TEXT("LeverNear")), Bite = M.Has(TEXT("Tongue"));
        const bool Wings = M.Has(TEXT("FlightNear")), Whip = M.Has(TEXT("Whip0Near0"));
        const bool Nest = M.Has(TEXT("Brood"));
        const double T0 = Q.HurtTime;
        const double Fold = Beat(T0, .0, .184, .241, .319);
        const double Launch = Beat(T0, .161, .301, .326, .442);
        const double Dip = Beat(T0, .306, .411, .473, .618);
        const double Roll = (Hooks ? 6 : Bite ? 9 : 11) * Wind - (Bite ? 5 : 9) * Dip + 6 * Flinch;
        const double Side = (Whip ? 15 : 9) * Wind - (Hooks ? 15 : 8) * Hit;
        const double Gait = Run * sin(Step * Circle);
        const double Depth = Wings ? 0. : 11 * Fold + 7 * Dip - 7 * Launch + 4 * Run * sin(Step * Circle * 2);
        if (Wings)
        {
            Height = 12 * sin(Time * 5.42) + 31 * Wind + 44 * Run + 37 * Recover;
            Pinions(M, 5.42 * Time, .44 * Launch);
        }
        else if (Nest || Bite)
            Height = (Nest ? 35 : 21) * Launch + 7 * Hit;
        M.Move(TEXT("Body"), V(5 * Gait, 11 * Fold - 13 * Hit, 3 * Breath - Depth - 8 * Flinch), Roll, Side,
               6 * Gait);
        M.Turn(TEXT("Gullet"), 4 * Breath + 8 * Wind - 4 * Hit + 4 * Flinch, 5 * Gait - 3 * Hit,
               3 * Wind - 5 * Hit);
        M.Turn(TEXT("Head"), -Roll * .67 + 11 * Wind + 7 * Launch + 5 * Snap, -Side * .57 - 5 * Gait);
        M.Turn(TEXT("Hinge"), -4 - 5 * Breath - (Bite ? 35 : 18) * Wind - (Bite ? 38 : 23) * Launch -
                                  12 * Recover + 6 * Snap);
        M.Turn(TEXT("Tongue"), 7 * sin(Time * 6) + 39 * Wind + 31 * Launch + 18 * Hit, 19 * Wind - 11 * Hit);
        M.Turn(TEXT("Lash"), 11 * sin(Time * 7) - 26 * Wind + 25 * Snap, 9 * sin(Time * 6.8));
        for (int S : {-1, 1})
        {
            const bool Lead = S < 0;
            if (Hooks)
            {
                const double Strike = Lead ? Hit : -.37 * Wind;
                const double Lift = Lead ? Wind : Recover;
                M.Turn(Key(TEXT("Lever"), S),
                       17 * (1 - Hit) + 4 * Breath - 32 * Lift - 54 * Strike + 16 * Recover,
                       S * (27 * Lift + 7 * Strike));
                M.Turn(Key(TEXT("Sickle"), S),
                       (Lead ? 39 : 19) * (1 - Hit) + 5 * Breath + 39 * Lift + 8 * Strike - 18 * Recover,
                       -8 * S * Lift);
                M.Turn(Key(TEXT("Edge"), S), 7 * Breath + 24 * Lift + 103 * Strike - 22 * Recover,
                       -9 * S * Strike);
            }
            if (Whip)
            {
                // Fan the resting tendrils above the eyes. Release them as
                // the torso coils, preserving the exact striking arc and tip.
                const double Rest = 1 - Beat(T0, .075, .203, .482, .803);
                const double Coil[] = {31, 12, -8, -15, -22, -14};
                const double SnapBack[] = {-54, -8, 26, 47, 40, 35};
                for (int J = 0; J < 2; ++J)
                    for (int I = 0; I < 6; ++I)
                    {
                        const double Drag = .026 * J + (Lead ? 0. : .044);
                        const double Lash = Beat(T0, .166 + .019 * I + Drag, .289 + .017 * I + Drag,
                                                 .401 + .015 * I + Drag, .729 + .025 * I);
                        const double Strength = J == 0 && Lead ? 1 : J == 1 ? .53 : .79;
                        const double Flick = sin(4.5 * Time - I * .81 + S * J);
                        const double Lift = Lead ? 42. + Rest * (22 + 14 * J) : 21. + Rest * (18 + 10 * J);
                        M.Turn(*FString::Printf(TEXT("Whip%d%s%d"), J, Lead ? TEXT("Near") : TEXT("Far"), I),
                               (I == 0 ? Lift * (1 - Hit) : 0.) + (5 - 2 * Rest) * Flick + Coil[I] * Wind +
                                   SnapBack[I] * Strength * Lash - 4 * Recover,
                               S * (5 * Flick + 7 * Wind - 2 * Snap));
                    }
                for (int I = 0; I < 5; ++I)
                    M.Turn(*FString::Printf(TEXT("Mask%d%s"), I, Lead ? TEXT("Near") : TEXT("Far")),
                           11 * sin(5 * Time + I) + 21 * Launch, S * 15 * Dip);
            }
            const int Count = M.Has(TEXT("Talus2Near")) ? 3 : 2;
            for (int I = 0; I < Count; ++I)
            {
                const FString KeyLeg =
                    FString::Printf(TEXT("Talus%d%s"), I, Lead ? TEXT("Near") : TEXT("Far"));
                if (Wings)
                {
                    M.Turn(*KeyLeg, -18 + 4 * Breath + (I == 0 ? 36 : 14) * Snap);
                    M.Turn(*(KeyLeg + TEXT("Shin")), -9 + 9 * Launch);
                }
                else
                    Bound(M, KeyLeg, FMath::Frac((Lead ? 0. : .5) + I * .43), I == 0, 16,
                          I == 0 ? 9 * Fold : 7 * Launch);
            }
        }
    }

    void Watcher(Skeleton &M)
    {
        const bool Seed = M.Has(TEXT("LeafNear")), Large = M.Has(TEXT("Dial2"));
        const double Pulse = Beat(Q.HurtTime, .014, .203, .241, .363);
        const double Brake = Beat(Q.HurtTime, .29, .416, .456, .784);
        const double Turn = Ease(Q.HurtTime, .073, .435);
        const double Cycle = Circle * Step;
        const double Speed = Seed ? 5.1 : 3.13;
        Height = (Seed ? 12 : 7) * sin(Speed * Time) + 16 * Run + 21 * Pulse - 9 * Brake + 17 * Recover;
        M.Move(TEXT("Body"), V(9 * Run * sin(Cycle), 17 * Pulse - 18 * Hit, 3 * Breath),
               4 * Breath + 15 * Pulse - 9 * Brake + 7 * Flinch, 10 * Pulse - 8 * Hit, 19 * Run * sin(Cycle));
        M.Turn(TEXT("Lens"), -2 * Breath - 3 * Pulse + 3 * Flinch, 9 * sin(Speed * Time * .5) + 13 * Wind);
        M.Turn(TEXT("Head"), -5 * Pulse + 2 * Brake, -12 * Wind);
        M.Turn(TEXT("Gem"), 13 * Breath, -6 * Breath);
        for (int J = 0; J < 3; ++J)
        {
            const int S = J == 1 ? -1 : 1;
            M.Turn(*FString::Printf(TEXT("Dial%d"), J),
                   S * ((J == 0   ? 66
                         : J == 1 ? 31
                                  : 18) *
                            Time +
                        180 * Turn),
                   17 * (J - 1) + 14 * Brake, 23 * S * sin((1 + .33 * J) * Time) + S * 28 * Pulse);
        }
        const int Count = M.Has(TEXT("Satellite7")) ? 8 : Seed ? 4 : 6;
        for (int J = 0; J < Count; ++J)
        {
            FName Stone(*FString::Printf(TEXT("Satellite%d"), J));
            const double Sign = J % 2 ? -1. : 1.;
            const double Radius = 1. + .06 * sin(Time * 4 + J) + .23 * Pulse * Sign + .13 * Brake;
            const double Spin = Time * (Large ? 19 : Seed ? 90 : 43) + Turn * 720. / Count;
            const V Center = M.At(TEXT("Body"));
            const V Rest = M.At(Stone);
            const V D = (Rest - Center).RotateAngleAxis(Spin, V(1, 0, 0)) * Radius;
            M.Move(Stone, Center + D - Rest, (Count == 8 ? 0 : -Spin) + 7 * Sign * Breath,
                   7 * Sign * Pulse + 9 * Brake);
        }
        for (int S : {-1, 1})
        {
            M.Turn(Key(TEXT("Lid"), S), S * (6 * Breath + 14 * Pulse - 18 * Recover));
            M.Turn(Key(TEXT("Leaf"), S), 9 * Breath + 17 * Pulse, S * 12 * Hit, S * 34 * sin(12 * Time));
            M.Turn(Key(TEXT("Wick0"), S), 9 * sin(Speed * Time + S) - 21 * Hit);
            M.Turn(Key(TEXT("Wick1"), S), 16 * sin(Speed * Time + .31 + S) - 25 * Hit);
            M.Turn(Key(TEXT("Tablet"), S), 4 * Breath - 16 * Pulse + 18 * Brake, 6 * S * Wind);
            M.Move(Key(TEXT("Twin"), S), V(0, -17 * Wind, 15 * S * sin(4 * Time)), 19 * S * Wind);
        }
    }

    // The Endless Shuttle skims low and comes up through the weave. The
    // Last Shuttle stalls high before a single heavy, descending pass.
    void ShuttlePass(Skeleton &M, bool Last)
    {
        const double T0 = Q.HurtTime;
        const double Moor = Beat(T0, .006, .172, .208, .374);
        const double Dart = Beat(T0, .202, .375, .42, .675);
        const double Wake = Beat(T0, .362, .488, .544, .786);
        const double Return = Beat(T0, .478, .656, .691, .927);
        const double Glide = sin(3.38 * Time);
        const double Sweep = Ease(T0, .143, .844);
        const double Path = sin(Circle * Sweep);
        const double Tilt = Last ? 3 + 2 * Glide + 18 * Moor - 17 * Dart - 9 * Wake + 8 * Return
                                 : -5 + 4 * Glide - 16 * Moor + 13 * Dart + 17 * Wake - 4 * Return;
        const double Turn = Last ? 15 * Moor - 9 * Dart - 4 * Wake
                                 : 5 * Breath - 21 * Moor - 11 * Dart + 10 * Path;
        const double Bank = Last ? 4 * Breath - 14 * Moor + 13 * Dart
                                 : 5 * Glide + 19 * Moor - 9 * Dart + 14 * Wake;
        Height = Last ? 5 * Glide + 42 * Moor - 2 * Dart - 10 * Wake + 19 * Return
                      : 8 * Glide - 29 * Moor - 18 * Dart + 37 * Wake + 9 * Return;
        Height += 13 * Run;
        M.Move(TEXT("Body"), V(Last ? 9 * Moor : -22 * Path, (Last ? 29 : 18) * Moor - 15 * Dart,
                               3 * Breath - 7 * Flinch),
               Tilt + 9 * Flinch, Turn, Bank);
        M.Turn(TEXT("Head"), -.39 * Tilt + (Last ? -7 : 5) * Moor + 4 * Flinch, -.68 * Turn);
        M.Turn(TEXT("Spool"), 0, (Last ? -1 : 1) * (Time * 91 + 360 * Sweep));
        // Keep the needle inside its guide. Its delayed thrust lets the
        // hull lead the strike, with the long vanes following the recoil.
        const double Needle = Beat(T0, Last ? .252 : .211, .372, .409, Last ? .586 : .516);
        M.Move(TEXT("Reed"), V(0, 14 * Moor - (Last ? 26 : 17) * Needle, 2 * Breath),
               3 * Breath + (Last ? -3 : 5) * Needle - 4 * Wake);
        for (int S : {-1, 1})
        {
            const TCHAR *Side = S < 0 ? TEXT("Near") : TEXT("Far");
            for (int I = 0; I < 4; ++I)
            {
                const double Wave = sin(4.59 * Time - .69 * I + .63 * S);
                const double Lag = .024 * I + (S < 0 ? 0. : .031);
                const double Flare = Beat(T0, .262 + Lag, .421 + Lag, .47 + Lag, .768 + Lag);
                const double Brake = Beat(T0, .406 + Lag, .554 + Lag, .608 + Lag, .83 + Lag);
                const double Spread = Last ? 10 * Moor - 18 * Flare + 17 * Brake
                                           : -17 * Moor + 27 * Flare - 14 * Brake;
                // The first gold sail carries a thread anchored to the keel.
                const double Tether = Last && I == 0 ? .36 : 1.;
                M.Turn(*FString::Printf(TEXT("Sail%d%s"), I, Side), Tether * (5 * Wave + Spread),
                       S * Tether * (7 * Glide + 17 * Moor - 11 * Flare),
                       S * Tether * (9 * Wave + 14 * Flare - 15 * Brake));
                M.Turn(*FString::Printf(TEXT("Tail%d%s"), I, Side), 7 * Wave - .69 * Spread,
                       S * (12 * Moor - 8 * Brake));
                M.Turn(*FString::Printf(TEXT("Tassel%d%s"), I, Side),
                       9 * cos(4.59 * Time - .69 * I + .63 * S) + (Last ? 13 : -14) * (Flare - Brake));
            }
        }
    }

    void Spinner(Skeleton &M)
    {
        const bool Flying = M.Has(TEXT("Skiff"));
        if (Flying)
        {
            const FName Mesh = M.Model;
            if (Mesh == TEXT("EndlessShuttle") || Mesh == TEXT("LastShuttle"))
                return ShuttlePass(M, Mesh == TEXT("LastShuttle"));
        }
        const bool Shears = M.Has(TEXT("ShearNear"));
        const double T0 = Q.HurtTime, Walk = sin(Step * Circle) * Run;
        const double Lock = Beat(T0, .055, .179, .277, .357);
        const double Draw = Beat(T0, .246, .365, .412, .594);
        const double Over = Beat(T0, .391, .532, .581, .777);
        const double Sweep = Ease(T0, .199, .735);
        const double Side = 22 * Lock - 21 * Hit + 11 * Over;
        const double Lean = 3 * Breath + (Flying ? 13 : 8) * Lock - 5 * Hit - 8 * Over;
        Height = Flying ? 11 * sin(Time * 4.34) + 36 * Lock + 22 * Run + 25 * Recover : 0.;
        M.Move(TEXT("Body"),
               V(-6 * Walk, 8 * Lock - 13 * Hit, -11 * Wind + 5 * Hit + 3 * Walk + 3 * Breath - 8 * Flinch),
               Lean + 8 * Flinch, Side - 7 * Walk, 5 * Walk + 6 * Wind);
        M.Turn(TEXT("Head"), -.61 * Lean - 7 * Wind + 9 * Hit, -Side * .84);
        const double Spin = Time * 97 + Sweep * 720;
        const bool Axle = M.Has(TEXT("Axle"));
        M.Turn(TEXT("Spool"), Axle ? Spin : 0, Axle ? 0 : Spin);
        // The needle slides through a brass guide before the legs recoil.
        M.Move(TEXT("Reed"), V(0, 19 * Lock - 34 * Draw, 3 * Breath + 5 * Draw),
               5 * sin(Time * 4.2) + 13 * Lock - 6 * Hit);
        for (int J = 0; J < 3; ++J)
            M.Turn(*FString::Printf(TEXT("Tower%d"), J), 9 * sin(4 * Time + J) + 19 * Lock - 11 * Hit,
                   126 * Time);
        for (int S : {-1, 1})
        {
            if (Shears)
                M.Turn(Key(TEXT("Shear"), S), S * (8 + 46 * Lock - 14 * Hit),
                       S * (12 + 23 * Wind - 19 * Snap));
            M.Turn(Key(TEXT("Fork"), S), 18 * sin(Time * 2.91 + S) + 42 * Lock - 67 * Hit, S * 9 * Wind);
            for (int J = 0; J < 4; ++J)
            {
                const double Wave = sin(Time * 5. + J * .71 + S);
                const TCHAR *SideLabel = S < 0 ? TEXT("Near") : TEXT("Far");
                M.Turn(*FString::Printf(TEXT("Tail%d%s"), J, SideLabel), 9 * Wave - 19 * Hit + 23 * Over,
                       11 * S * Wind);
                M.Turn(*FString::Printf(TEXT("Tassel%d%s"), J, SideLabel),
                       14 * cos(Time * 5. + J * .71 + S) + 26 * Draw - 14 * Over);
                M.Turn(*FString::Printf(TEXT("Sail%d%s"), J, SideLabel), 12 * Wave - 22 * Hit, S * 34 * Wind,
                       S * 33 * sin(Time * 7.35 - J * .57));
            }
            if (!Flying)
                for (int J = 0; J < 2; ++J)
                    Bound(M, FString::Printf(TEXT("Beam%d%s"), J, S < 0 ? TEXT("Near") : TEXT("Far")),
                          FMath::Frac((S < 0 ? .02 : .5) + J * .43), J == 0, 23,
                          J == 0 ? 17 * Lock : 7 * Draw);
        }
    }

    void Knotted(Skeleton &M)
    {
        const double T0 = Q.HurtTime;
        const double Gather = Beat(T0, .0, .163, .196, .31);
        const double Flex = Beat(T0, .201, .316, .328, .444);
        const double Twist = 16 * Gather - 19 * Hit + 5 * Recover;
        const double Course = sin(4.8 * Time) + 2 * Run * sin(Circle * Step);
        const double Throw = Beat(T0, .334, .409, .443, .653);
        Height = 9 * sin(Time * 4.17) + 16 * Run + 23 * Gather + 21 * Hit + 23 * Recover;
        M.Move(TEXT("Body"), V(4 * Course, 16 * Gather - 13 * Hit, 4 * Breath),
               5 * Breath + 11 * Gather - 9 * Throw + 7 * Flinch, Twist, 6 * Course);
        M.Turn(TEXT("Braid"), 4 * Breath, 13 * Gather - 16 * Snap);
        for (int I = 0; I < 3; ++I)
        {
            const double Spin = 360 * Ease(T0, .095, .704);
            M.Turn(*FString::Printf(TEXT("Loop%d"), I), (I % 2 ? 1 : -1) * (Time * (67 + 18 * I) + Spin),
                   25 * cos(Time * 3 - I) + 15 * Wind, 11 * Course);
            const double Wake = sin(5.1 * Time - I * .58);
            const double Bend = (I == 0   ? 21
                                 : I == 1 ? 5
                                          : -18) *
                                    Gather +
                                (I == 0   ? -26
                                 : I == 1 ? -7
                                          : 19) *
                                    Hit +
                                (I == 0 ? 17 : -7) * Recover;
            M.Turn(*FString::Printf(TEXT("Cord%d"), I), 5 * Wake + Bend, 4 * Wake + 9 * Flex);
        }
        M.Turn(TEXT("Head"), -6 * Breath + 8 * Wind + 19 * Hit + 7 * Flex - 13 * Recover, -Twist);
        M.Move(TEXT("Needle"), V(0, -16 * Hit, 8 * Snap), 5 * Breath + 7 * Hit);
        for (int S : {-1, 1})
        {
            M.Turn(Key(TEXT("Shear"), S), S * (8 + 33 * Wind - 19 * Hit), S * 13 * Wind);
            const TCHAR *Tag = S < 0 ? TEXT("Near") : TEXT("Far");
            for (int J = 0; J < 4; ++J)
            {
                for (int I = 0; I < 3; ++I)
                {
                    const double Phase = 5 * Time - .9 * I - .25 * J;
                    M.Turn(*FString::Printf(TEXT("Strip%d%s%d"), J, Tag, I),
                           7 * sin(Phase) - 16 * Flex + 13 * Throw -
                               (I == 0   ? 49
                                : I == 1 ? 22
                                         : 6) *
                                   Beat(T0, .19 + .016 * I, .351, .501, .778 + .018 * I),
                           S * 5 * cos(Phase));
                    M.Turn(*FString::Printf(TEXT("Fray%d%s%d"), I, Tag, J),
                           9 * cos(Phase - .42 * J + S) + 5 * Wind - 6 * Hit, S * 11 * sin(Phase));
                }
            }
        }
    }

    void Engine(Skeleton &M)
    {
        const bool Torn = M.Has(TEXT("Sunder"));
        const bool Star = M.Has(TEXT("Pole"));
        const double Charge = Beat(Q.HurtTime, .014, .206, .239, .373);
        const double Release = Beat(Q.HurtTime, .181, .359, .429, .702);
        const double Rotation = Ease(Q.HurtTime, .101, .771);
        Height = 8 * sin(Time * 3.18) + 29 * Charge - 9 * Hit + 21 * Recover + 27 * Run;
        M.Move(TEXT("Body"), V(7 * Breath, 17 * Wind - 16 * Hit, 5 * Breath),
               6 * Breath + 21 * Wind - 11 * Hit + 11 * Flinch, 9 * Wind - 8 * Snap);
        M.Turn(TEXT("Axle"), -6 * Breath + 7 * Recover, 7 * sin(Time * 2.47));
        M.Turn(TEXT("Head"), -11 * Wind + 7 * Hit, 6 * Recover - 6 * Breath);
        M.Turn(TEXT("Gem"), sin(Time * 4) * 9);
        for (int I = 0; I < 3; ++I)
        {
            const double S = I == 1 ? 1. : -1.;
            M.Turn(*FString::Printf(TEXT("Orrery%d"), I), S * ((34 + 14 * I) * Time + Rotation * 180),
                   (I - 1) * (36 + 9 * Breath) * (1 - Release),
                   (I - 1) * (21 * sin(Time * 2.7 - I) + 39 * Charge));
        }
        for (int I = 0; I < 6; ++I)
        {
            const FName Satellite(*FString::Printf(TEXT("Source%d"), I));
            const V Base = M.At(TEXT("Axle"));
            const double Sign = I % 2 ? -1 : 1;
            const double Twist = Time * (Star ? 56 : 22) + 360 * Rotation;
            const double Stretch =
                1 + .034 * sin(Time * 5 + I * .71) + (Torn ? .33 : .21) * Charge - .21 * Release;
            const V Rest = M.At(Satellite);
            const V Away = (Rest - Base).RotateAngleAxis(Twist, V(1, 0, 0)) * Stretch;
            M.Move(Satellite, Base + Away - Rest, -Twist, Sign * 27 * Wind);
        }
        for (int S : {-1, 1})
            for (int I = 0; I < 5; ++I)
                M.Turn(*FString::Printf(TEXT("Ribbon%s%d"), S < 0 ? TEXT("Near") : TEXT("Far"), I),
                       12 * sin(Time * 5 + I + S) + 18 * Wind - 17 * Hit, 12 * S * Wind);
    }

    // The World Weaver works the heddles with opposing hands. The Origin
    // gathers the six strands into one light between both palms, then opens
    // the entire fan. Both casts leave from the actual gem in the near palm.
    void FinalWeave(Skeleton &M, bool Origin)
    {
        const double T0 = Q.HurtTime;
        const double Gather = Beat(T0, .008, .177, .207, .363);
        const double Send = Beat(T0, Origin ? .205 : .163, .358, .419, Origin ? .699 : .579);
        const double Open = Beat(T0, .18, .361, .487, .784);
        const double Trail = Beat(T0, .37, .492, .519, .722);
        const double Settle = Beat(T0, .469, .621, .659, .91);
        const double Shuttle = sin(Time * 4.12);
        const double Bend = Origin ? -14 * Gather + 7 * Open - 7 * Trail
                                   : 11 * Gather - 15 * Send + 8 * Settle;
        const double Twist = Origin ? -13 * Gather + 12 * Send - 11 * Settle
                                    : 25 * Gather - 19 * Send - 9 * Trail + 5 * Shuttle;
        const double Lean = Origin ? 4 * Breath - 11 * Gather + 8 * Send
                                   : 3 * Breath + 7 * Gather - 9 * Open;
        Height = Origin ? 4 * Breath - 8 * Gather + 6 * Open - 4 * Settle
                        : 6 * Shuttle + 13 * Gather - 10 * Send + 9 * Settle;
        Height += 11 * Run;
        Offset = -34 * Beat(Q.HitTime, .05, .32, .383, .676);
        M.Move(TEXT("Body"), V(4 * Breath, 12 * Gather - 16 * Send + 8 * Settle, -6 * Flinch),
               .48 * Bend + 6 * Flinch, .52 * Twist, .6 * Lean);
        M.Turn(TEXT("Mantle"), .52 * Bend + 2 * Breath + 4 * Flinch, .48 * Twist, .4 * Lean);
        M.Turn(TEXT("Head"), -.81 * Bend - 2 * Breath - 5 * Gather + 13 * Flinch, -Twist - 6 + 8 * Flinch, -.6 * Lean);
        const double Turn = Origin ? 18 * Time - 34 * Gather + 360 * Ease(T0, .178, .889)
                                   : -31 * Time - 360 * Ease(T0, .059, .773);
        // Keep the rotating rim behind the crest when the shoulders twist.
        M.Move(TEXT("Halo"), V(Origin ? 57. : 0., 0, Origin ? -6 - 11 * Open : 0.), Turn, -Twist, -Lean);
        M.Turn(TEXT("Gem"), -137 * Time + 51 * Gather, 15 * Breath);
        for (int I = 0; I < 10; ++I)
            M.Turn(*FString::Printf(TEXT("Fold%d"), I),
                   5 * sin(3 * Time - .77 * I) + 11 * Gather - 19 * Open + 7 * Settle - 13 * Flinch,
                   5 * Breath - .47 * Twist);
        for (int S : {-1, 1})
        {
            const bool Near = S < 0;
            const TCHAR *Tag = Near ? TEXT("Near") : TEXT("Far");
            // Aim in stage space, leaving a gap between the lit hand and brow.
            // The far elbow leads on the draw, the near palm on the release.
            V Aim;
            double Wrist;
            if (Origin)
            {
                Aim = Near ? V(12 + 19 * Gather - 4 * Open, -13 - 23 * Gather - 38 * Send,
                               -14 + 28 * Gather + 59 * Send - 13 * Trail)
                           : V(-19 - 19 * Gather + 27 * Open, -21 - 23 * Gather + 62 * Send,
                               38 + 22 * Gather + 32 * Open - 12 * Settle);
                Wrist = Near ? -7 - 18 * Send + 11 * Trail : 124 + 27 * Gather - 104 * Open;
            }
            else
            {
                Aim = Near ? V(8 + 9 * Gather - 7 * Send, -10 + 35 * Gather - 38 * Send + 22 * Settle,
                               -17 - 16 * Gather + 19 * Send - 15 * Trail + 7 * Shuttle)
                           : V(-12 + 20 * Gather - 8 * Open, -12 - 5 * Gather + 57 * Send,
                               42 + 29 * Gather - 46 * Send - 9 * Shuttle);
                Wrist = Near ? 6 + 23 * Gather - 12 * Send : 58 + 39 * Gather - 81 * Send;
            }
            M.Reach(M.Index(Key(TEXT("Raise"), S)), M.Index(Key(TEXT("Sleeve"), S)),
                    M.Index(Key(TEXT("Grasp"), S)), Aim + V(3 * S * Breath, 3 * Breath + (Near ? 26 : 12) * Flinch,
                                                               4 * Breath + (Near ? -14 : 13) * Flinch),
                    Wrist - 20 * Aftershock(.039), S * (11 * Gather - 17 * Open));
            for (int I = 0; I < 4; ++I)
                M.Turn(*FString::Printf(TEXT("Digit%s%d"), Tag, I),
                       5 * sin(4 * Time + I) + 25 * Gather - 38 * Open);
            const int Count = Origin ? 6 : 3;
            for (int I = 0; I < Count; ++I)
            {
                const double Rank = I / double(Count - 1) - .5;
                const double Phase = .019 * I + (Near ? 0. : .032);
                const double Fan = Beat(T0, .171 + Phase, .344 + Phase, .447 + Phase, .72 + Phase);
                const double BeatArm = (I == 1 ? -1 : 1) * (Shuttle * 5 + 18 * (Gather - Fan + Settle));
                const double Spread = Origin ? Rank * (11 - 27 * Gather + 52 * Fan) : BeatArm;
                M.Turn(*FString::Printf(TEXT("Quill%s%d"), Tag, I), Spread - 19 * Aftershock(.02 + Phase),
                       S * (Origin ? 9 * Gather + 13 * Fan : .52 * BeatArm));
                M.Turn(*FString::Printf(TEXT("Nib%s%d"), Tag, I),
                       (Origin ? .39 * Spread + 7 * Trail : -.87 * BeatArm) + 14 * Aftershock(.068 + Phase),
                       S * 6 * Breath);
            }
        }
    }

    void Architect(Skeleton &M)
    {
        const FName Mesh = M.Model;
        if (Mesh == TEXT("WorldLoom") || Mesh == TEXT("TheOrigin"))
            return FinalWeave(M, Mesh == TEXT("TheOrigin"));
        const bool Origin = M.Has(TEXT("Origin")), Breaker = M.Has(TEXT("Sever"));
        const bool Draft = M.Has(TEXT("Draft"));
        const double T0 = Q.HurtTime;
        const double Load = Beat(T0, .005, .18, .198, .339);
        const double Reach = Beat(T0, .169, .344, .401, .679);
        const double Open = Beat(T0, .056, .258, .38, .794);
        // The Architect measures a chord then drops the lit hand to draw
        // it across the floor. The Unmaker coils low and rips the spell up
        // and back, so the shoulders follow opposite paths at the release.
        const double Drag = Beat(T0, .303, .482, .508, .756);
        const double Settle = Beat(T0, .501, .651, .67, .923);
        const double Bend = Breaker ? -19 * Load + 17 * Reach - 13 * Drag + 5 * Settle
                          : Draft   ? 18 * Load - 24 * Reach + 12 * Settle
                                    : 12 * Load - 13 * Reach;
        const double Tilt = 2.6 * Breath + Bend + 9 * Flinch;
        const double Turn = Breaker ? -32 * Wind + 34 * Drag - 9 * Settle
                          : Draft   ? 31 * Wind - 23 * Reach - 11 * Drag + 7 * Settle
                                    : 23 * Wind - 18 * Reach - 7 * Recover;
        Height = 7 * sin(Time * 3.33) + 18 * Run;
        Height += Breaker ? -22 * Load + 22 * Reach + 11 * Drag - 6 * Settle
                : Draft   ? 32 * Load - 16 * Reach + 9 * Settle
                          : 27 * Load - 8 * Reach + 13 * Recover;
        Offset = -34 * Beat(Q.HitTime, .05, .32, .383, .676);
        M.Move(TEXT("Body"), V(4 * Breath, 9 * Load - 13 * Reach, 3 * Breath - 8 * Flinch), .49 * Tilt,
               Turn * .45, -6 * Wind);
        M.Turn(TEXT("Mantle"), .56 * Tilt, Turn * .63, 5 * Wind - 7 * Reach);
        M.Turn(TEXT("Head"), -Tilt * .79 - 5 * Breath - 6 * Wind + 17 * Flinch, -Turn - 7 * Breath + 8 * Flinch);
        const double HaloSpin = Draft ? 4 * Breath + 90 * Ease(T0, .023, .91)
                                : Breaker            ? 19 * Breath - 81 * Open
                                                     : Time * 24 + 360 * Ease(T0, .035, .878);
        M.Turn(TEXT("Halo"), HaloSpin, -Turn, 9 * Breath);
        M.Turn(TEXT("Gem"), -120 * Time, 19 * Breath);
        for (int J = 0; J < 10; ++J)
            M.Turn(*FString::Printf(TEXT("Fold%d"), J), 7 * sin(3 * Time - 1.22 * J) + 18 * Load - 17 * Hit,
                   7 * Breath);
        for (int S : {-1, 1})
        {
            const bool Near = S < 0;
            const TCHAR *Tag = Near ? TEXT("Near") : TEXT("Far");
            const double Wave = sin(Time * 4.23 + S);
            V Aim(8 * S * Breath, 2 * Wave, 9 * Wave + 14);
            double Wrist = 6 * Wave + 28 * Load - 11 * Reach;
            if (Breaker)
            {
                Aim += Near ? V(-17 * Load + 9 * Reach, -25 * Load - 55 * Reach - 42 * Drag,
                                -26 * Wind + 32 * Reach + 26 * Drag - 11 * Settle)
                            : V(-7 * Open, 42 * Load + 26 * Drag, 69 * Load - 26 * Reach + 16 * Settle);
                Wrist += Near ? -61 * Load + 17 * Drag : 28 * Load - 47 * Reach;
            }
            else if (Draft)
            {
                Aim += Near ? V(14 * Load, 12 * Load - 22 * Reach + 26 * Drag,
                                79 * Load - 18 * Reach - 23 * Drag + 18 * Settle)
                            : V(-27 * Load + 11 * Reach, -26 * Load + 73 * Reach,
                                -11 * Load + 53 * Reach + 22 * Drag);
                Wrist += Near ? 21 * Load - 34 * Reach - 23 * Drag : -41 * Load + 59 * Reach;
            }
            else
                Aim += Near ? V(19 * Load, 41 * Load - 39 * Reach, 61 * Load + 11 * Reach)
                            : V(-39 * Load, -17 * Load + 63 * Reach, 26 * Load + (Origin ? 42 : 11) * Open);
            Aim += V(0, Near ? 22 : 12, Near ? -15 : 12) * Flinch;
            Wrist -= 20 * Aftershock(.039);
            M.Reach(M.Index(Key(TEXT("Raise"), S)), M.Index(Key(TEXT("Sleeve"), S)),
                    M.Index(Key(TEXT("Grasp"), S)), Aim, Wrist, S * (19 * Load + 7 * Hit));
            for (int I = 0; I < 4; ++I)
                M.Turn(*FString::Printf(TEXT("Digit%s%d"), Tag, I),
                       sin(4 * Time + I) * 7 + 23 * Load - 34 * Reach);
            for (int I = 0; I < (Origin ? 6 : 3); ++I)
            {
                const double Rank = I / (Origin ? 5. : 2.) - .5;
                const double Delay = (Near ? I : 2 - I) * .04 + (Near ? .0 : .06);
                const double Fan = Beat(T0 - Delay, .14, .336, .389, .697);
                const double Flick = (Breaker ? -39 : Draft ? 31 : 0) * Rank * Fan;
                const double Draw = Beat(T0, .015 + I * .021, .209 + I * .017, .37, .746 + I * .019);
                M.Turn(*FString::Printf(TEXT("Quill%s%d"), Tag, I),
                       6 * sin(3 * Time - I * .44) - 12 * Load + (29 * Rank + 7) * Draw + Flick - 19 * Aftershock(.031 + Delay),
                       S * (14 * Open - 19 * Reach));
                M.Turn(*FString::Printf(TEXT("Nib%s%d"), Tag, I),
                       6 * sin(3 * Time - I * .44 - .91) + 32 * Rank * Draw + 16 * Reach - 26 * Recover - 1.45 * Flick + 14 * Aftershock(.073 + Delay),
                       S * (13 * Reach - 11 * Recover));
            }
        }
    }

    void Insect(Skeleton &M)
    {
        const bool Wings = M.Has(TEXT("WingNear"));
        const bool Silk = M.Has(TEXT("Silk"));
        const bool Mantis = M.Has(TEXT("ScytheNear"));
        const bool Spider = M.Has(TEXT("Leg3Near"));
        const double Tap = sin(Step * Circle * 2) * Run;
        if (Wings)
        {
            Height = 8 * sin(Time * 5.8) + 45 * Q.Approach + (Silk ? 26 : 41) * Wind +
                     (Silk ? 14 : -4) * Hit + (Silk ? 55 : 15) * Recover;
            M.Turn(TEXT("Body"), 4 * Breath + 16 * Wind - (Silk ? 5 : 12) * Hit + 11 * Flinch,
                   Silk ? 11 * Wind - 9 * Recover : 0, Silk ? 24 * Wind - 23 * Recover : 0);
            M.Turn(TEXT("Head"), -3 * Breath - 10 * Wind + 8 * Hit);
            M.Turn(TEXT("Tail"), 9 * Breath - 24 * Wind + 14 * Hit - 18 * Recover);
            M.Turn(TEXT("Sting"), 13 * sin(Time * 5.8 - .5) + 35 * Hit - 22 * Wind);
        }
        else
        {
            const double Crouch = Spider ? 17 : Mantis ? 10 : 9;
            const double Apex = Beat(Q.HurtTime, .206, .302, .305, .38);
            Height = (Mantis   ? 4
                      : Spider ? 29
                               : 17) *
                         Apex +
                     (Spider ? 13 * Hit : 0.) + (Mantis ? 1 : 9) * Beat(Q.HurtTime, .448, .549, .577, .696);
            M.Move(TEXT("Body"), V(0, Wind * 6 - 7 * Hit, 2 * Breath - Crouch * Wind + 3 * Tap + 2 * Hit),
                   (Spider ? 13 : -9) * Wind + (Spider ? 7 : 4) * Hit + 8 * Flinch, 4 * Tap);
            M.Turn(TEXT("Head"), 4 * Breath + (Spider ? 31 : -13) * Wind + (Spider ? 9 : 4) * Hit +
                                     7 * Flinch - 6 * Recover);
            M.Turn(TEXT("Tail"), -6 * Breath + 18 * Wind - 8 * Recover);
            if (Mantis)
                M.Turn(TEXT("Neck"), 3 * Breath + 17 * Wind - 13 * Hit - 4 * Recover);
        }
        for (int S : {-1, 1})
        {
            M.Turn(Key(TEXT("Antenna"), S), 11 * sin(6.2 * Time + S) + 22 * Wind - 30 * Snap);
            M.Turn(Key(TEXT("Jaw"), S), -9 * Wind + 17 * Snap, S * (5 + 3 * Breath + 28 * Wind - 8 * Hit));
            M.Turn(Key(TEXT("Shell"), S), -3 * Breath - 12 * Wind + 5 * Recover, 0, S * (4 + 14 * Wind));
            if (Wings)
            {
                const double Flap = Time * (Silk ? 19 : 34) + .19 * S;
                M.Turn(Key(TEXT("Wing"), S), -12 * cos(Flap), -S * 12 * sin(Flap), S * (19 + 34 * sin(Flap)));
                M.Turn(Key(TEXT("Hindwing"), S), 14 * cos(Flap - .7), -S * 9 * sin(Flap),
                       S * (18 + 36 * sin(Flap - .7)));
            }
            if (Mantis)
            {
                const double Lead = S < 0 ? 1. : .38;
                // Fold behind the brow, extend shoulder then elbow, release
                // the hook last and carry it below the line of the cut.
                M.Turn(Key(TEXT("Arm"), S),
                       4 * sin(Time * 3 + S) + Lead * (32 * Wind + 37 * Hit) - 12 * Flinch);
                M.Turn(Key(TEXT("Elbow"), S), Lead * (-9 * Wind - 54 * Hit + 7 * Recover));
                M.Turn(Key(TEXT("Scythe"), S),
                       Lead * (4 * Breath - 4 * Wind + 83 * Snap + 42 * Hit - 8 * Recover));
            }
        }
        for (int S : {-1, 1})
        {
            const int N = Mantis ? 2 : Spider ? 4 : 3;
            for (int I = 0; I < N; ++I)
            {
                const FString Name = FString::Printf(TEXT("Leg%d%s"), I, S < 0 ? TEXT("Near") : TEXT("Far"));
                if (Wings)
                {
                    M.Turn(*Name, 12 * sin(5 * Time + I) + (I == 0 ? 61 : 26) * Hit - 21 * Wind);
                    M.Turn(*(Name + TEXT("Shin")), 16 * sin(5 * Time + I - .6) + 26 * Hit);
                }
                else
                {
                    const bool Front = I == 0;
                    Bound(M, Name, (S < 0) * .5 + I * (Spider ? .39 : .5), Front,
                          Spider   ? 35
                          : Mantis ? 17
                                   : 26,
                          Front ? (Spider ? 17 : 12) * Wind : 0, Spider && Front && S < 0 ? 14 * Hit : 0);
                }
            }
        }
    }
};
} // namespace

TArray<FVector> Feet(USkeletalMeshComponent *Rig)
{
    TArray<FVector> Contact;
    Skeleton M(Rig);
    for (int Index = 1; Index < M.Ref.GetNum(); ++Index)
    {
        if (!M.Ref.GetBoneName(Index).ToString().EndsWith(TEXT("Foot")))
            continue;
        const FVector P = M.Frame(Index, true).GetLocation();
        if (P.Z <= 31.)
            Contact.Add(P);
    }
    return Contact;
}

double GuardHeight(USkeletalMeshComponent *Rig, const Form &Shape, double Scale)
{
    Skeleton M(Rig);
    const FName Anchor = M.Has(TEXT("Head")) ? FName(TEXT("Head")) : FName(TEXT("Body"));
    return FMath::Clamp(M.At(Anchor, true).Z * Scale + Shape.Lift - 3., 71., 139.);
}

FTransform Joint(USkeletalMeshComponent *Rig, FName Name)
{
    const int32 Bone = Rig->GetBoneIndex(Name);
    return Bone != INDEX_NONE ? Rig->GetBoneTransform(Bone) : Rig->GetComponentTransform();
}

FTransform Held(USkeletalMeshComponent *Rig, FName Hand, FName Grip)
{
    const auto &Ref = Rig->GetSkinnedAsset()->GetRefSkeleton();
    auto Rest = [&](FName Name) {
        FTransform Place = FTransform::Identity;
        for (int Index = Ref.FindBoneIndex(Name); Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
            Place = Place * Ref.GetRefBonePose()[Index];
        return Place;
    };
    return FTransform(Rest(Grip).GetLocation()).GetRelativeTransform(Rest(Hand)) * Joint(Rig, Hand);
}

FTransform Control(const FReferenceSkeleton &Ref, FName Model, const Form &Shape, const Cue &Action,
                   TArray<FTransform> &Pose, const TArray<FTransform> *Contact)
{
    auto Perform = [&](Skeleton &M, Motion &Anim) {
        Anim.Grounded = Shape.Lift == 0;
        Anim.Art = Shape.Cast;
        if (M.Has(TEXT("Coil0")))
            Anim.Serpent(M);
        else if (M.Has(TEXT("Ring5")))
            Anim.Grub(M);
        else if (M.Has(TEXT("Lick")))
            Anim.Toad(M);
        else if (M.Has(TEXT("Stem0")))
            Anim.Plant(M);
        else if (M.Has(TEXT("Spine")) && M.Has(TEXT("FrontNearFoot")))
            Anim.Beast(M);
        else if (M.Has(TEXT("Company")))
            Anim.Soldier(M);
        else if (M.Has(TEXT("Chest")))
            Anim.Fighter(M);
        else if (M.Has(TEXT("Gullet")))
            Anim.Nightmare(M);
        else if (M.Has(TEXT("FlightNear")))
            Anim.Flight(M);
        else if (M.Has(TEXT("Keel")) || M.Has(TEXT("Hood")) || M.Has(TEXT("Sway0")))
            Anim.Sea(M);
        else if (M.Has(TEXT("KnuckleNear")))
            Anim.Elder(M);
        else if (M.Has(TEXT("Vortex")))
            Anim.Tempest(M);
        else if (M.Has(TEXT("Dial0")))
            Anim.Watcher(M);
        else if (M.Has(TEXT("Heddle")))
            Anim.Spinner(M);
        else if (M.Has(TEXT("Braid")))
            Anim.Knotted(M);
        else if (M.Has(TEXT("Mantle")))
            Anim.Architect(M);
        else if (M.Has(TEXT("Axle")))
            Anim.Engine(M);
        else
            Anim.Insect(M);
    };

    // Sample contact on the same skeleton and timeline. This also works
    // if a slow frame skips the exact moment of impact.
    FName AimJoint;
    double Pitch = 0.;
    Motion Anim(Action);
    Anim.Landing = Action.Mark;
    if (Action.HurtTime >= .0 && Action.HurtTime < .94)
    {
        Cue KeyFrame = Action;
        KeyFrame.Clock += Rowan::Contact - Action.HurtTime;
        KeyFrame.HurtTime = Rowan::Contact;
        KeyFrame.HitTime = 100.;
        KeyFrame.Approach = 0.;
        Skeleton Sample(Ref, Model);
        if (Contact)
        {
            Sample.Local = *Contact;
            Sample.HasClip = true;
        }
        Motion AtStrike(KeyFrame);
        AtStrike.Landing = Action.Mark;
        Perform(Sample, AtStrike);
        if (!Sample.Has(TEXT("Channel")) && !AtStrike.Rooted)
        {
            // Breathing and wingbeats advance throughout the swing. Aim the
            // nearest long link of the striking chain without moving the feet.
            // Choose a height inside the hero's guard while retaining distinct
            // low bites and high overhead cuts, at both presentation scales.
            const V Tip = Sample.At(TEXT("Impact"));
            const double Z = Tip.Z * Action.Size + Shape.Lift + AtStrike.Height - 3.;
            const double Gap = (FMath::Clamp(Z, 82., 158.) - Z) / Action.Size;
            if (FMath::Abs(Gap) > .01)
            {
                int Index = Sample.Index(TEXT("Impact"));
                while (Index != INDEX_NONE && Index != Sample.Index(TEXT("Body")) && Index > 0)
                {
                    const V D = Tip - Sample.Frame(Index).GetLocation();
                    if (D.Y < -56.)
                    {
                        const double R = FMath::Sqrt(D.Y * D.Y + D.Z * D.Z);
                        const double Desired = FMath::Clamp((D.Z + Gap) / R, -.99, .99);
                        Pitch =
                            FMath::Clamp(FMath::RadiansToDegrees(asin(Desired) - asin(D.Z / R)), -28., 28.);
                        AimJoint = Sample.Ref.GetBoneName(Index);
                        if (FMath::Abs(Pitch) < 26. && FMath::Abs(Desired) < .98)
                            break;
                    }
                    Index = Sample.Ref.GetParentIndex(Index);
                }
                if (!AimJoint.IsNone())
                    Sample.Turn(AimJoint, Pitch);
            }
        }
        const double End = Sample.Has(TEXT("Channel")) ? Action.Mark - 18.
                                                       : -82. - Sample.At(TEXT("Impact")).Y * Action.Size;
        Anim.Landing = FMath::Clamp(End, -24., Sample.Has(TEXT("ScytheNear")) ? 241. : 224.);
    }
    Skeleton M(Ref, Model);
    M.Local = MoveTemp(Pose);
    M.HasClip = Contact != nullptr;
    Perform(M, Anim);
    if (!AimJoint.IsNone())
        M.Turn(AimJoint, Pitch * Beat(Action.HurtTime, .143, Rowan::Contact, .402, .662));
    if (Action.Fall > 0. && M.Has(TEXT("Origin")))
    {
        // The Origin pitches onto its face. The wheel keeps turning on
        // its own axle until the rim touches down behind the shoulders.
        const double F = Action.Fall;
        const double Arch = Beat(F, 0., .105, .135, .34);
        const double Fold = Ease(F, .16, .48);
        const double Spring = Beat(F, .48, .505, .51, .55);
        const double Weight = Ease(F, .474, .555);
        const T Wheel = M.Frame(M.Index(TEXT("Halo")));
        M.Turn(TEXT("Body"), 16 * Arch - 72 * Fold + 4 * Spring + 16 * Weight, 9 * Arch - 12 * Fold, -8 * Fold);
        M.Turn(TEXT("Mantle"), 8 * Arch - 8 * Ease(F, .27, .47));
        M.Turn(TEXT("Head"), 10 * Arch - 12 * Ease(F, .25, .4) + 24 * Ease(F, .4, .49) - 14 * Weight);
        for (int I = 0; I < 10; ++I)
            M.Turn(*FString::Printf(TEXT("Fold%d"), I), 76 * Ease(F, .34 + .005 * I, .56 + .004 * I));
        for (int S : {-1, 1})
        {
            const double Limp = Ease(F, .19 + .026 * S, .46 + .02 * S);
            M.Turn(Key(TEXT("Raise"), S), 19 * Arch + 46 * Limp, S * 19 * Arch, S * 24 * Limp);
            M.Turn(Key(TEXT("Sleeve"), S), -23 * Weight);
            M.Turn(Key(TEXT("Grasp"), S), -46 * Limp + 12 * Weight);
        }
        T Rim = Wheel;
        const double Tilt = Ease(F, .31, .56) - .064 * Beat(F, .56, .58, .582, .62);
        const FQuat Level = FRotator(-90., 0., 0.).Quaternion() * M.Frame(M.Index(TEXT("Halo")), true).GetRotation();
        const FQuat Spin = FRotator(0, 0, -22 * Arch).Quaternion() * Wheel.GetRotation();
        Rim.SetRotation(FQuat::Slerp(Spin, Level, Tilt));
        Rim.SetLocation(FMath::Lerp(Wheel.GetLocation(), V(-68., 148., 23.), Tilt));
        M.Set(M.Index(TEXT("Halo")), Rim);
    }
    else if (Action.Fall > 0.)
    {
        // A stagger ripples into the extremities and the spine gives way
        // before the departing material reveals the last embers.
        const double Kick = Beat(Action.Fall, 0., .108, .159, .38);
        const double Sink = Ease(Action.Fall, .13, .57);
        const double Release = Ease(Action.Fall, .066, .33);
        M.Move(TEXT("Body"), V(-7 * Kick, 6 * Kick, -26 * Sink), 9 * Kick - 21 * Sink, -11 * Kick, 15 * Sink);
        M.Turn(TEXT("Chest"), 7 * Kick - 18 * Sink, -11 * Release);
        M.Turn(TEXT("Head"), 13 * Kick - 31 * Release, 7 * Kick);
        M.Turn(TEXT("Hinge"), -16 * Release);
        M.Turn(TEXT("Tail"), -22 * Kick + 31 * Sink);
        M.Turn(TEXT("Gullet"), 9 * Kick - 21 * Sink);
        for (int S : {-1, 1})
        {
            for (auto Name : {TEXT("Arm"), TEXT("Gust"), TEXT("Raise"), TEXT("Lever")})
                M.Turn(Key(Name, S), 18 * Kick - 39 * Release, S * 10 * Kick, S * 26 * Kick);
            M.Turn(Key(TEXT("Flight"), S), 17 * Kick, S * 11 * Release, S * 47 * Sink);
            M.Turn(Key(TEXT("Wing"), S), -21 * Release, S * 9 * Kick, S * 39 * Sink);
            M.Turn(Key(TEXT("Brace"), S), -23 * Release, S * 21 * Kick);
        }
    }
    const V Position(0, Anim.GroundY() + 566 * Action.Approach, Shape.Lift + Anim.Height - 3.);
    Pose = MoveTemp(M.Local);
    return M.Placement(Position, Action.Size);
}

FVector GuardPoint(USkeletalMeshComponent *Rig, const Form &Shape, Cue Action, double UntilHit, bool Live, bool Short)
{
    const bool Hook = Short && Rig->GetBoneIndex(TEXT("ScytheNear")) != INDEX_NONE;
    const FName Target = Hook ? TEXT("ScytheNear") : Rig->GetBoneIndex(TEXT("Head")) != INDEX_NONE ? TEXT("Head") : TEXT("Body");
    const bool Coil = Rig->GetBoneIndex(TEXT("Coil4")) != INDEX_NONE;
    // Chasing a moving joint can reverse a cut. Even the idle motion
    // matters on a short blade. Sample the opponent at the same cue
    // through the windup and follow-through.
    if (Live && (Short || (Coil && Action.HurtTime + UntilHit >= 0. && Action.HurtTime + UntilHit < .94)))
    {
        Action.Clock += UntilHit;
        Action.HurtTime += UntilHit;
        Action.HitTime = Rowan::Contact;
        Action.Approach = 0.;
        Skeleton Sample(Rig);
        const T World = CastChecked<UBeastMotion>(Rig->GetAnimInstance())->Preview(Shape, Action, Sample.Local);
        FVector Aim = Sample.At(Coil && Action.HurtTime < .94 ? FName(TEXT("Coil4")) : Target);
        // The hare's head pivot is at the neck. Meet the near cheek
        // before a diving head can engulf the whole working blade.
        if (Short && Sample.Has(TEXT("Cottontail")) && Sample.Has(TEXT("EarNear")))
            Aim = FMath::Lerp(Aim, Sample.At(TEXT("EarNear")), .25);
        return World.GetLocation() + Aim * Action.Size;
    }
    return Joint(Rig, Target).GetLocation();
}

static FVector Trace(USkinnedMeshComponent *Rig, const Cue &Action)
{
    const V Source = Rig->GetBoneLocation(TEXT("Impact"));
    if (Rig->GetBoneIndex(TEXT("Channel")) != INDEX_NONE)
        return FMath::Lerp(Source, V(-26, -82, 131), Ease(Action.HurtTime, .234, Rowan::Contact));
    return Source;
}

FVector Animate(USkeletalMeshComponent *Rig, const Form &Shape, const Cue &Action)
{
    if (!Cast<UBeastMotion>(Rig->GetAnimInstance()))
        Rig->SetAnimInstanceClass(UBeastMotion::StaticClass());
    CastChecked<UBeastMotion>(Rig->GetAnimInstance())->Advance(Shape, Action);
    return Trace(Rig, Action);
}

FVector Animate(UPoseableMeshComponent *Rig, const Form &Shape, const Cue &Action)
{
    Skeleton M(Rig);
    const T World = Control(M.Ref, M.Model, Shape, Action, M.Local, nullptr);
    Rig->BoneSpaceTransforms = MoveTemp(M.Local);
    Rig->SetWorldTransform(World);
    Rig->MarkRefreshTransformDirty();
    Rig->RefreshBoneTransforms();
    return Trace(Rig, Action);
}

void Loom(UPoseableMeshComponent *Rig, const Whirl &How)
{
    Skeleton M(Rig);
    const double Time = How.Clock;
    // The body faces -Y with its right side on -X. Weight, chest, head and
    // plumes are each a little later than the one before.
    M.Move(TEXT("Body"), V(3. * sin(Time * .8), -.25 * How.Bow, How.Heave + 2.5 * sin(Time * 1.3)), -.35 * How.Bow, .4 * How.Turn, .4 * How.Bank);
    M.Turn(TEXT("Vortex"), -.65 * How.Bow + 1.6 * sin(Time * 1.3 - .5), .6 * How.Turn, .6 * How.Bank);
    M.Turn(TEXT("Head"), .8 * How.Bow - How.Nod + 2. * sin(Time * 1.1 - 1.), How.Look, -.7 * How.Bank);
    M.Turn(TEXT("Jaw"), 4. - 34. * How.Jaw);
    for (int J = 0; J < 4; ++J)
    {
        const double Wave = sin(Time * 1.7 - 1.17 * J);
        M.Move(*FString::Printf(TEXT("Whirl%d"), J), V(Wave * (3 + 2 * J), .1 * How.Bow * J, 0.), Wave * 5, How.Spin * Time * (119 + J * 28), 5. * cos(Time * 1.3 - J));
        for (int S : {-1, 1})
            M.Turn(*FString::Printf(TEXT("Smoke%d%s"), J, S < 0 ? TEXT("Near") : TEXT("Far")),
                   9. * sin(Time * 1.9 + J * .9 + S) + (J - 1.5) * 13. * How.Wide, S * (6. * sin(Time * 1.4 + J) - 34. * How.Wide), S * 18. * How.Wide);
    }
    for (int S : {-1, 1})
    {
        const int I = S < 0 ? 0 : 1;
        const V Hand(How.Hands[I].X, -How.Hands[I].Y, How.Hands[I].Z);
        M.Reach(M.Index(Key(TEXT("Gust"), S)), M.Index(Key(TEXT("Brace"), S)), M.Index(Key(TEXT("Palm"), S)), Hand, -How.Wrists[I]);
        for (int J = 0; J < 4; ++J)
            M.Turn(*FString::Printf(TEXT("Claw%d%s"), J, S < 0 ? TEXT("Near") : TEXT("Far")), 52. * How.Claws[I] + 4. * sin(Time * 2.1 + J), (J - 1.5) * -9. * FMath::Max(0., -How.Claws[I]));
    }
    M.PublishFilm(Rig, V::ZeroVector, How.Size);
    FTransform World = Rig->GetComponentTransform() * FTransform(FRotator(0., How.Heading + 90., 0.).Quaternion());
    World.AddToTranslation(How.Foot);
    Rig->SetWorldTransform(World);
}

void Lay(UPoseableMeshComponent *Rig, TFunctionRef<FTransform(double)> Path, const Swim &How)
{
    Skeleton M(Rig);
    // Stay close to the body, so that it is never taken for out of sight.
    const V Home = Path(0.).GetLocation();
    const TCHAR *Spine[] = {TEXT("Body"), TEXT("Keel"), TEXT("Head"), TEXT("Fluke0"), TEXT("Fluke1"), TEXT("Fluke2"), TEXT("Fluke3")};
    const double Until[] = {-29., -67., -149., 64., 108., 145., 192.};
    FQuat Turned[UE_ARRAY_COUNT(Spine)];
    constexpr double Axis = 98.;
    for (int I = 0; I < UE_ARRAY_COUNT(Spine); ++I)
    {
        const int Bone = M.Index(Spine[I]);
        if (Bone == INDEX_NONE)
            continue;
        T Rest = M.Frame(Bone, true);
        const double From = Rest.GetLocation().Y;
        const T A = Path(From * How.Size), B = Path(Until[I] * How.Size);
        const V Along = (B.GetLocation() - A.GetLocation()).GetSafeNormal() * (Until[I] > From ? 1. : -1.);
        const V Lift = V::VectorPlaneProject(A.GetRotation().GetUpVector() + B.GetRotation().GetUpVector(), Along).GetSafeNormal();
        const FQuat Way = FMatrix(Along ^ Lift, Along, Lift, V::ZeroVector).ToQuat();
        Turned[I] = Way;
        Rest.SetLocation((A.GetLocation() - Home) / How.Size + Way.RotateVector(Rest.GetLocation() - V(0., From, Axis)));
        Rest.SetRotation(Way * Rest.GetRotation());
        M.Set(Bone, Rest);
    }
    // The rest hangs from the spine and moves in the frame of its own part.
    const auto Part = [&](FName Name, int On, double Roll, double Yaw = 0., double Bank = 0.) {
        const int Bone = M.Index(Name);
        if (Bone == INDEX_NONE)
            return;
        T Pose = M.Frame(Bone);
        Pose.SetRotation(Turned[On] * FRotator(Bank, Yaw, Roll).Quaternion() * Turned[On].Inverse() * Pose.GetRotation());
        M.Set(Bone, Pose);
    };
    const double Time = How.Clock, Flow = How.Beat * sin(1.9 * Time);
    Part(TEXT("Chin"), 2, 6. - 40. * How.Jaw - 2. * sin(1.3 * Time));
    Part(TEXT("Crown"), 2, 4. - 16. * How.Crest);
    for (int S : {-1, 1})
    {
        Part(Key(TEXT("Gills"), S), 1, 0., -S * (3. + 13. * How.Gills + 3. * sin(1.3 * Time)));
        Part(Key(TEXT("Fin"), S), 1, 4. * Flow, S * 24. * (How.Spread - .4), S * (10. * Flow + 12. * How.Spread));
        Part(Key(TEXT("Fan"), S), 1, -6. * Flow, S * 9. * How.Spread, S * (13. * How.Beat * sin(1.9 * Time - .9) + 9. * How.Spread));
        const double Wave = 1.7 * Time + S * .6;
        Part(Key(TEXT("Barb"), S), 2, 7. * sin(Wave) - 22. * How.Jaw, -S * 5. * sin(Wave * .7), -S * 58. * How.Hang);
        Part(Key(TEXT("BarbTip"), S), 2, 11. * sin(Wave - 1.1), 0., S * 7. * cos(Wave - .8));
        Part(Key(TEXT("BarbEnd"), S), 2, 15. * sin(Wave - 2.1), 0., S * 9. * cos(Wave - 1.9));
        // The upper lid slides over the ball, about the line between its corners.
        if (const int Lid = M.Index(Key(TEXT("Lid"), S)); Lid != INDEX_NONE)
        {
            T Pose = M.Frame(Lid);
            Pose.SetRotation(Turned[2] * FQuat(V(0., cos(.3), sin(.3)), S * 1.04 * How.Lids) * Turned[2].Inverse() * Pose.GetRotation());
            M.Set(Lid, Pose);
        }
    }
    M.PublishFilm(Rig, Home, How.Size);
}
} // namespace Bestiary

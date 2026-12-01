#pragma once

#include "CoreMinimal.h"

enum class ESRSceneId : uint8
{
	Alku = 0,       // 0.00 .. 69.88   Intro titles + scrolling twilight horizon
	U2A,            // 69.88 .. 96.01  3D Space Fleet Attack (original U2A 3D scene)
	PAM,            // 96.01 .. 104.00 Praxis Cataclysmic Explosion
	BegLogo,        // 104.00 .. 114.00 SECOND REALITY Title Screen
	Glenz,          // 114.00 .. 158.54 3D Translucent Glenz Crystals + Checkerboard Floor
	Tunneli,        // 158.54 .. 173.31 3D Neon Dot Tunnel
	Techno,         // 173.31 .. 212.00 Techno Interference Circles & Kaleidoscope Bars
	Panic,          // 212.00 .. 236.07 Panic Fakeout Curtain & Collapse
	Forest,         // 236.07 .. 265.60 Emerald Forest Mountain Scroller
	Lens,           // 265.60 .. 272.99 Refracting Crystal Magnifying Lens
	Rotozoomer,     // 272.99 .. 311.75 Infinite 4K Spinning Rotozoomer
	Plasma,         // 311.75 .. 348.68 4K Multi-Palette Interference Plasma
	PlasmaCube,     // 348.68 .. 378.21 3D Tumbling Plasma Cube
	Dots,           // 378.21 .. 415.13 Mini Vector Balls (3D Glowing Particle Formations)
	Water,          // 415.13 .. 444.67 Mirror Spheres & Flaming Sword Reflection Scroller
	Comanche,       // 444.67 .. 474.20 3D Voxel Sinus Landscape Flythrough
	JPLogo,         // 474.20 .. 496.00 Jelly Picture Drop (Ice Kingdom Valkyrie)
	U2E,            // 496.00 .. 561.00 3D Vector City Flythrough (original U2E 57-object scene)
	EndLogo,        // 561.00 .. 577.00 Future Crew Metallic Hex Nuts Finale
	Credits,        // 577.00 .. 649.00 All 21 Authentic Future Crew Credit Cards
	EndScrl,        // 649.00 .. 748.00 Complete 380-line Assembly '93 End Scroller
	Count
};

struct FSRSceneInfo
{
	ESRSceneId Id;
	const TCHAR* Name;
	const TCHAR* Subtitle;
	double StartSec;
	double EndSec;
};

struct FSRCreditCard
{
	const TCHAR* PicName;
	const TCHAR* Line1;
	const TCHAR* Line2;
	const TCHAR* Line3;
	const TCHAR* Line4;
};

namespace SRTimeline
{
	static constexpr double TotalDurationSec = 748.0;
	static constexpr double Act2OffsetSec = 114.0;
	static constexpr double Act3OffsetSec = 496.0;

	static const FSRSceneInfo Scenes[] =
	{
		{ ESRSceneId::Alku,       TEXT("01 / ALKU"),          TEXT("Intro & Horizon (Skaven)"),          0.00,   69.88 },
		{ ESRSceneId::U2A,        TEXT("02 / U2A"),           TEXT("3D Space Fleet Attack"),            69.88,   96.01 },
		{ ESRSceneId::PAM,        TEXT("03 / PAM"),           TEXT("Praxis Explosion"),                 96.01,  104.00 },
		{ ESRSceneId::BegLogo,    TEXT("04 / SECOND REALITY"),TEXT("Title Reveal"),                    104.00,  114.00 },
		{ ESRSceneId::Glenz,      TEXT("05 / GLENZ"),         TEXT("3D Translucent Crystal Vectors"),  114.00,  158.54 },
		{ ESRSceneId::Tunneli,    TEXT("06 / TUNNELI"),       TEXT("3D Neon Dot Tunnel"),              158.54,  173.31 },
		{ ESRSceneId::Techno,     TEXT("07 / TECHNO"),        TEXT("Interference Circles & Bars"),     173.31,  212.00 },
		{ ESRSceneId::Panic,      TEXT("08 / PANIC"),         TEXT("Panic Fakeout Curtain"),           212.00,  236.07 },
		{ ESRSceneId::Forest,     TEXT("09 / FOREST"),        TEXT("Emerald Mountain Scroller"),       236.07,  265.60 },
		{ ESRSceneId::Lens,       TEXT("10 / LENS"),          TEXT("Crystal Magnifying Sphere"),       265.60,  272.99 },
		{ ESRSceneId::Rotozoomer, TEXT("11 / ROTOZOOMER"),    TEXT("Infinite 4K Spinning Plane"),      272.99,  311.75 },
		{ ESRSceneId::Plasma,     TEXT("12 / PLASMA"),        TEXT("4K Interference Plasma"),          311.75,  348.68 },
		{ ESRSceneId::PlasmaCube, TEXT("13 / PLASMA CUBE"),   TEXT("3D Tumbling Plasma Monolith"),     348.68,  378.21 },
		{ ESRSceneId::Dots,       TEXT("14 / DOTS"),          TEXT("Mini Vector Balls"),               378.21,  415.13 },
		{ ESRSceneId::Water,      TEXT("15 / WATER"),         TEXT("Mirror Spheres & Sword"),          415.13,  444.67 },
		{ ESRSceneId::Comanche,   TEXT("16 / COMANCHE"),      TEXT("3D Voxel Sinus Landscape"),        444.67,  474.20 },
		{ ESRSceneId::JPLogo,     TEXT("17 / JELLY PIC"),     TEXT("Ice Kingdom Jelly Drop"),          474.20,  496.00 },
		{ ESRSceneId::U2E,        TEXT("18 / U2E CITY"),      TEXT("3D Vector City Flythrough"),       496.00,  561.00 },
		{ ESRSceneId::EndLogo,    TEXT("19 / FUTURE CREW"),   TEXT("End Picture Reveal"),              561.00,  577.00 },
		{ ESRSceneId::Credits,    TEXT("20 / CREDITS"),       TEXT("The Future Crew"),                 577.00,  649.00 },
		{ ESRSceneId::EndScrl,    TEXT("21 / END SCROLLER"),  TEXT("Assembly '93 Greetings"),          649.00,  748.00 },
	};

	static constexpr int32 NumScenes = UE_ARRAY_COUNT(Scenes);

	inline int32 FindSceneIndex(double TimeSec)
	{
		for (int32 i = 0; i < NumScenes; ++i)
		{
			if (TimeSec < Scenes[i].EndSec)
			{
				return i;
			}
		}
		return NumScenes - 1;
	}

	static const FSRCreditCard CreditCards[] =
	{
		{ TEXT("pic01"),  TEXT("GRAPHICS - MARVEL"),         TEXT("MUSIC - SKAVEN"),        TEXT("CODE - WILDFIRE"),   TEXT("") },
		{ TEXT("pic02"),  TEXT("GRAPHICS - MARVEL"),         TEXT("MUSIC - SKAVEN"),        TEXT("CODE - PSI"),        TEXT("") },
		{ TEXT("pic03"),  TEXT("GRAPHICS - MARVEL"),         TEXT("MUSIC - SKAVEN"),        TEXT("CODE - WILDFIRE"),   TEXT("ANIMATION - TRUG") },
		{ TEXT("pic04"),  TEXT("GRAPHICS - PIXEL"),          TEXT(""),                      TEXT(""),                  TEXT("") },
		{ TEXT("pic05"),  TEXT("GRAPHICS - PIXEL"),          TEXT("MUSIC - PURPLE MOTION"), TEXT("CODE - PSI"),        TEXT("") },
		{ TEXT("pic05b"), TEXT("MUSIC - PURPLE MOTION"),     TEXT("CODE - TRUG"),           TEXT(""),                  TEXT("") },
		{ TEXT("pic06"),  TEXT("MUSIC - PURPLE MOTION"),     TEXT("CODE - PSI"),            TEXT(""),                  TEXT("") },
		{ TEXT("pic07"),  TEXT("MUSIC - PURPLE MOTION"),     TEXT("CODE - PSI"),            TEXT(""),                  TEXT("") },
		{ TEXT("pic08"),  TEXT("GRAPHICS - PIXEL"),          TEXT("MUSIC - PURPLE MOTION"), TEXT(""),                  TEXT("") },
		{ TEXT("pic09"),  TEXT("GRAPHICS - PIXEL"),          TEXT("MUSIC - PURPLE MOTION"), TEXT("CODE - TRUG"),       TEXT("RENDERING - TRUG") },
		{ TEXT("pic10"),  TEXT("GRAPHICS - PIXEL, SKAVEN"),  TEXT("MUSIC - PURPLE MOTION"), TEXT("CODE - PSI"),        TEXT("") },
		{ TEXT("pic10b"), TEXT("GRAPHICS - PIXEL, SKAVEN"),  TEXT("MUSIC - PURPLE MOTION"), TEXT("CODE - PSI"),        TEXT("") },
		{ TEXT("pic11"),  TEXT("MUSIC - PURPLE MOTION"),     TEXT("CODE - WILDFIRE"),       TEXT(""),                  TEXT("") },
		{ TEXT("pic12"),  TEXT("MUSIC - PURPLE MOTION"),     TEXT("CODE - WILDFIRE"),       TEXT(""),                  TEXT("") },
		{ TEXT("pic13"),  TEXT("MUSIC - PURPLE MOTION"),     TEXT("CODE - PSI"),            TEXT(""),                  TEXT("") },
		{ TEXT("pic14"),  TEXT("GRAPHICS - PIXEL"),          TEXT("MUSIC - PURPLE MOTION"), TEXT("CODE - TRUG"),       TEXT("RENDERING - TRUG") },
		{ TEXT("pic14b"), TEXT("MUSIC - PURPLE MOTION"),     TEXT("CODE - PSI"),            TEXT(""),                  TEXT("") },
		{ TEXT("pic15"),  TEXT("GRAPHICS - MARVEL"),         TEXT("MUSIC - PURPLE MOTION"), TEXT("CODE - PSI"),        TEXT("") },
		{ TEXT("pic16"),  TEXT("MUSIC - SKAVEN"),            TEXT("CODE - PSI"),            TEXT(""),                  TEXT("") },
		{ TEXT("pic17"),  TEXT("GRAPHICS - PIXEL"),          TEXT("MUSIC - PURPLE MOTION"), TEXT(""),                  TEXT("") },
		{ TEXT("pic18"),  TEXT("GRAPHICS - PIXEL"),          TEXT("MUSIC - PURPLE MOTION"), TEXT("CODE - WILDFIRE"),   TEXT("") },
	};

	static constexpr int32 NumCreditCards = UE_ARRAY_COUNT(CreditCards);
}

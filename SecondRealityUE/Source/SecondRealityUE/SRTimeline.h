#pragma once

#include "CoreMinimal.h"

enum class ESRSceneId : uint8
{
	Alku = 0,       // 0.00 .. 81.50   Intro titles (16.01, 24.01, 29.88) + scrolling twilight horizon (37.88..81.50)
	U2A,            // 81.50 .. 104.00 3D Space Fleet Attack synced to RUMBLE.1 (84.01s) & RUMBLE.2 (92.01s)
	PAM,            // 104.00 .. 106.75 Praxis Explosion synced to BOOM1 (104.00s) & SWOOSH (104.85s) over horizon
	BegLogo,        // 106.75 .. 116.50 SECOND REALITY Title Screen emerging from whiteout
	Glenz,          // 116.50 .. 161.04 3D Translucent Glenz Crystals + Checkerboard Floor (beat drop 124.12s)
	Tunneli,        // 161.04 .. 175.81 3D Neon Dot Tunnel
	Techno,         // 175.81 .. 214.50 Techno Interference Circles & Kaleidoscope Bars
	Panic,          // 214.50 .. 238.57 Panic Fakeout Curtain & Collapse
	Forest,         // 238.57 .. 268.10 Emerald Forest Mountain Scroller
	Lens,           // 268.10 .. 275.49 Refracting Crystal Magnifying Lens
	Rotozoomer,     // 275.49 .. 314.25 Infinite 4K Spinning Rotozoomer
	Plasma,         // 314.25 .. 351.18 4K Multi-Palette Interference Plasma
	PlasmaCube,     // 351.18 .. 380.71 3D Tumbling Plasma Monolith
	Dots,           // 380.71 .. 417.63 Mini Vector Balls (3D Glowing Particle Formations)
	Water,          // 417.63 .. 447.17 Mirror Spheres & Flaming Sword Reflection Scroller
	Comanche,       // 447.17 .. 476.70 3D Voxel Sinus Landscape Flythrough
	JPLogo,         // 476.70 .. 498.50 Jelly Picture Drop (Ice Kingdom Valkyrie)
	U2E,            // 498.50 .. 563.50 3D Vector City Flythrough (original U2E 57-object scene)
	EndLogo,        // 563.50 .. 579.50 Future Crew Metallic Hex Nuts Finale
	Credits,        // 579.50 .. 651.50 All 21 Authentic Future Crew Credit Cards
	EndScrl,        // 651.50 .. 750.50 Complete 380-line Assembly '93 End Scroller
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
	static constexpr double TotalDurationSec = 750.5;
	static constexpr double Act2OffsetSec = 116.5;
	static constexpr double Act3OffsetSec = 498.5;

	static const FSRSceneInfo Scenes[] =
	{
		{ ESRSceneId::Alku,       TEXT("01 / ALKU"),          TEXT("Intro & Horizon (Skaven)"),          0.00,   81.50 },
		{ ESRSceneId::U2A,        TEXT("02 / U2A"),           TEXT("3D Space Fleet Attack"),            81.50,  104.00 },
		{ ESRSceneId::PAM,        TEXT("03 / PAM"),           TEXT("Praxis Explosion"),                104.00,  106.75 },
		{ ESRSceneId::BegLogo,    TEXT("04 / SECOND REALITY"),TEXT("Title Reveal"),                    106.75,  116.50 },
		{ ESRSceneId::Glenz,      TEXT("05 / GLENZ"),         TEXT("3D Translucent Crystal Vectors"),  116.50,  161.04 },
		{ ESRSceneId::Tunneli,    TEXT("06 / TUNNELI"),       TEXT("3D Neon Dot Tunnel"),              161.04,  175.81 },
		{ ESRSceneId::Techno,     TEXT("07 / TECHNO"),        TEXT("Interference Circles & Bars"),     175.81,  214.50 },
		{ ESRSceneId::Panic,      TEXT("08 / PANIC"),         TEXT("Panic Fakeout Curtain"),           214.50,  238.57 },
		{ ESRSceneId::Forest,     TEXT("09 / FOREST"),        TEXT("Emerald Mountain Scroller"),       238.57,  268.10 },
		{ ESRSceneId::Lens,       TEXT("10 / LENS"),          TEXT("Crystal Magnifying Sphere"),       268.10,  275.49 },
		{ ESRSceneId::Rotozoomer, TEXT("11 / ROTOZOOMER"),    TEXT("Infinite 4K Spinning Plane"),      275.49,  314.25 },
		{ ESRSceneId::Plasma,     TEXT("12 / PLASMA"),        TEXT("4K Interference Plasma"),          314.25,  351.18 },
		{ ESRSceneId::PlasmaCube, TEXT("13 / PLASMA CUBE"),   TEXT("3D Tumbling Plasma Monolith"),     351.18,  380.71 },
		{ ESRSceneId::Dots,       TEXT("14 / DOTS"),          TEXT("Mini Vector Balls"),               380.71,  417.63 },
		{ ESRSceneId::Water,      TEXT("15 / WATER"),         TEXT("Mirror Spheres & Sword"),          417.63,  447.17 },
		{ ESRSceneId::Comanche,   TEXT("16 / COMANCHE"),      TEXT("3D Voxel Sinus Landscape"),        447.17,  476.70 },
		{ ESRSceneId::JPLogo,     TEXT("17 / JELLY PIC"),     TEXT("Ice Kingdom Jelly Drop"),          476.70,  498.50 },
		{ ESRSceneId::U2E,        TEXT("18 / U2E CITY"),      TEXT("3D Vector City Flythrough"),       498.50,  563.50 },
		{ ESRSceneId::EndLogo,    TEXT("19 / FUTURE CREW"),   TEXT("End Picture Reveal"),              563.50,  579.50 },
		{ ESRSceneId::Credits,    TEXT("20 / CREDITS"),       TEXT("The Future Crew"),                 579.50,  651.50 },
		{ ESRSceneId::EndScrl,    TEXT("21 / END SCROLLER"),  TEXT("Assembly '93 Greetings"),          651.50,  750.50 },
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

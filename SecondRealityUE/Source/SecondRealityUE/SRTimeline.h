#pragma once

#include "CoreMinimal.h"

enum class ESRSceneId : uint8
{
	Alku = 0,       // 0.00 .. 81.50   Intro titles (16.01, 24.01, 29.88) + scrolling twilight horizon (37.88..81.50)
	U2A,            // 81.50 .. 104.00 3D Space Fleet Attack synced to RUMBLE.1 (84.01s) & RUMBLE.2 (92.01s)
	PAM,            // 104.00 .. 106.75 Praxis Explosion synced to BOOM1 (104.00s) & SWOOSH (104.85s) over horizon
	BegLogo,        // 106.75 .. 116.07 SECOND REALITY Title Screen (MUSIC1 starts at 109.00s over title!)
	Glenz,          // 116.07 .. 153.54 3D Translucent Glenz Crystals + Checkerboard Floor (chessboard slam on 116.62s / M1 7.62s bass drop!)
	Tunneli,        // 153.54 .. 168.31 3D Neon Dot Tunnel
	Techno,         // 168.31 .. 207.00 Techno Interference Circles & Kaleidoscope Bars
	Panic,          // 207.00 .. 231.07 Panic Fakeout Curtain & Collapse
	Forest,         // 231.07 .. 260.60 Emerald Forest Mountain Scroller
	Lens,           // 260.60 .. 267.99 Refracting Crystal Magnifying Lens
	Rotozoomer,     // 267.99 .. 306.75 Infinite 4K Spinning Rotozoomer
	Plasma,         // 306.75 .. 343.68 4K Multi-Palette Interference Plasma
	PlasmaCube,     // 343.68 .. 373.21 3D Tumbling Plasma Monolith
	Dots,           // 373.21 .. 410.13 Mini Vector Balls (3D Glowing Particle Formations)
	Water,          // 410.13 .. 439.67 Mirror Spheres & Flaming Sword Reflection Scroller
	Comanche,       // 439.67 .. 469.20 3D Voxel Sinus Landscape Flythrough
	JPLogo,         // 469.20 .. 491.00 Jelly Picture Drop (Ice Kingdom Valkyrie)
	U2E,            // 491.00 .. 556.00 3D Vector City Flythrough (original U2E 57-object scene)
	EndLogo,        // 556.00 .. 572.00 Future Crew Metallic Hex Nuts Finale
	Credits,        // 572.00 .. 644.00 All 21 Authentic Future Crew Credit Cards
	EndScrl,        // 644.00 .. 743.00 Complete 380-line Assembly '93 End Scroller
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
	static constexpr double TotalDurationSec = 743.0;
	static constexpr double Act2OffsetSec = 109.0;
	static constexpr double Act3OffsetSec = 491.0;

	static const FSRSceneInfo Scenes[] =
	{
		{ ESRSceneId::Alku,       TEXT("01 / ALKU"),          TEXT("Intro & Horizon (Skaven)"),          0.00,   81.50 },
		{ ESRSceneId::U2A,        TEXT("02 / U2A"),           TEXT("3D Space Fleet Attack"),            81.50,  104.00 },
		{ ESRSceneId::PAM,        TEXT("03 / PAM"),           TEXT("Praxis Explosion"),                104.00,  106.75 },
		{ ESRSceneId::BegLogo,    TEXT("04 / SECOND REALITY"),TEXT("Title Reveal"),                    106.75,  116.07 },
		{ ESRSceneId::Glenz,      TEXT("05 / GLENZ"),         TEXT("3D Translucent Crystal Vectors"),  116.07,  153.54 },
		{ ESRSceneId::Tunneli,    TEXT("06 / TUNNELI"),       TEXT("3D Neon Dot Tunnel"),              153.54,  168.31 },
		{ ESRSceneId::Techno,     TEXT("07 / TECHNO"),        TEXT("Interference Circles & Bars"),     168.31,  207.00 },
		{ ESRSceneId::Panic,      TEXT("08 / PANIC"),         TEXT("Panic Fakeout Curtain"),           207.00,  231.07 },
		{ ESRSceneId::Forest,     TEXT("09 / FOREST"),        TEXT("Emerald Mountain Scroller"),       231.07,  260.60 },
		{ ESRSceneId::Lens,       TEXT("10 / LENS"),          TEXT("Crystal Magnifying Sphere"),       260.60,  267.99 },
		{ ESRSceneId::Rotozoomer, TEXT("11 / ROTOZOOMER"),    TEXT("Infinite 4K Spinning Plane"),      267.99,  306.75 },
		{ ESRSceneId::Plasma,     TEXT("12 / PLASMA"),        TEXT("4K Interference Plasma"),          306.75,  343.68 },
		{ ESRSceneId::PlasmaCube, TEXT("13 / PLASMA CUBE"),   TEXT("3D Tumbling Plasma Monolith"),     343.68,  373.21 },
		{ ESRSceneId::Dots,       TEXT("14 / DOTS"),          TEXT("Mini Vector Balls"),               373.21,  410.13 },
		{ ESRSceneId::Water,      TEXT("15 / WATER"),         TEXT("Mirror Spheres & Sword"),          410.13,  439.67 },
		{ ESRSceneId::Comanche,   TEXT("16 / COMANCHE"),      TEXT("3D Voxel Sinus Landscape"),        439.67,  469.20 },
		{ ESRSceneId::JPLogo,     TEXT("17 / JELLY PIC"),     TEXT("Ice Kingdom Jelly Drop"),          469.20,  491.00 },
		{ ESRSceneId::U2E,        TEXT("18 / U2E CITY"),      TEXT("3D Vector City Flythrough"),       491.00,  556.00 },
		{ ESRSceneId::EndLogo,    TEXT("19 / FUTURE CREW"),   TEXT("End Picture Reveal"),              556.00,  572.00 },
		{ ESRSceneId::Credits,    TEXT("20 / CREDITS"),       TEXT("The Future Crew"),                 572.00,  644.00 },
		{ ESRSceneId::EndScrl,    TEXT("21 / END SCROLLER"),  TEXT("Assembly '93 Greetings"),          644.00,  743.00 },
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

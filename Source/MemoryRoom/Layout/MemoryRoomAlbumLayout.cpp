// Fill out your copyright notice in the Description page of Project Settings.

#include "Layout/MemoryRoomAlbumLayout.h"

namespace
{
	// The page size the templates are authored on.
	constexpr float MRAlbumLayout_ReferencePageWidth = 32.0f;
	constexpr float MRAlbumLayout_ReferencePageHeight = 28.0f;

	// Fewer photos than this can only happen when the whole album is that small.
	constexpr int32 MRAlbumLayout_MinPhotosPerSpread = 4;

	// Roll bands per class (artist.md): hero 0 to +-2 degrees, others +-3 to +-7.
	constexpr float MRAlbumLayout_HeroMaxRoll = 2.0f;
	constexpr float MRAlbumLayout_OtherMinRoll = 3.0f;
	constexpr float MRAlbumLayout_OtherMaxRoll = 7.0f;

	using MRAlbumLayout_Size = EMemoryRoomAlbumSlotSize;

	// The eight templates. Spread centimetres on the 32 x 28 reference page: U across the
	// spread from the spine (left page negative), V up from the middle of the page. Each sketch
	// is the open spread, one character about 2 cm, '|' the spine; digits are the fill order
	// and H is the hero. Every template keeps one hero, leaves a patch of bare black card, and
	// turns neighbouring prints opposite ways; boxes touch only where a slight overlap is meant.

	// 0. Hero left, four right. The classic: a big moment, then the bits around it.
	//  +--------------------------------+
	//  |                |               |
	//  |  HHHHHHHHHHHHH | 2222222 3333  |
	//  |  HHHHHHHHHHHHH | 2222222 3333  |
	//  |  HHHHHHHHHHHHH | 2222222       |
	//  |  HHHHHHHHHHHHH |       55555   |
	//  |  HHHHHHHHHHHHH | 4444 555555   |
	//  |  HHHHHHHHHHHHH | 4444 55555    |
	//  |                | 4444          |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots0[] = {
		{ -15.4f,  1.0f, 25.6f, 20.4f, MRAlbumLayout_Size::Hero,    1.5f, 0 },
		{  10.0f,  4.6f, 15.4f, 13.0f, MRAlbumLayout_Size::Medium, -3.5f, 0 },
		{  23.6f,  6.8f, 10.8f,  9.0f, MRAlbumLayout_Size::Small,   5.5f, 0 },
		{   8.4f, -7.0f, 11.6f,  8.6f, MRAlbumLayout_Size::Small,   4.0f, 0 },
		{  21.2f, -4.4f, 12.4f, 10.6f, MRAlbumLayout_Size::Small,  -6.0f, 1 },
	};

	// 1. Four left, hero right. A cascade down the left page leads the eye to the hero.
	//  +--------------------------------+
	//  |  1111          |               |
	//  |  1111 2222222  |  HHHHHHHHHHH  |
	//  |       2222222  |  HHHHHHHHHHH  |
	//  |       2222222  |  HHHHHHHHHHH  |
	//  |  33333         |  HHHHHHHHHHH  |
	//  |  33333  44444  |  HHHHHHHHHHH  |
	//  |  33333  44444  |               |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots1[] = {
		{ -22.6f,  6.8f, 11.0f,  9.0f, MRAlbumLayout_Size::Small,  -4.5f, 0 },
		{ -10.4f,  4.0f, 14.4f, 13.0f, MRAlbumLayout_Size::Medium,  3.0f, 1 },
		{ -21.6f, -6.4f, 12.2f,  9.6f, MRAlbumLayout_Size::Small,   5.0f, 0 },
		{  -8.6f, -7.2f, 10.4f,  8.4f, MRAlbumLayout_Size::Small,  -6.0f, 0 },
		{  15.8f, -0.4f, 22.0f, 22.4f, MRAlbumLayout_Size::Hero,   -1.2f, 0 },
	};

	// 2. Big moment left. Only three companions; the bottom right corner stays bare.
	//  +--------------------------------+
	//  |  HHHHHHHHHHHHH | 22222222      |
	//  |  HHHHHHHHHHHHH | 22222222      |
	//  |  HHHHHHHHHHHHH | 22222222 3333 |
	//  |  HHHHHHHHHHHHH |          3333 |
	//  |  HHHHHHHHHHHHH | 4444444  3333 |
	//  |  HHHHHHHHHHHHH | 4444444       |
	//  |                | 4444444       |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots2[] = {
		{ -15.6f,  0.4f, 26.4f, 21.4f, MRAlbumLayout_Size::Hero,   -1.0f, 0 },
		{  10.6f,  4.9f, 15.8f, 12.6f, MRAlbumLayout_Size::Medium,  4.0f, 0 },
		{  23.8f, -1.2f, 10.6f, 12.4f, MRAlbumLayout_Size::Small,  -5.0f, 0 },
		{   9.8f, -6.6f, 13.0f,  9.4f, MRAlbumLayout_Size::Small,  -3.5f, 0 },
	};

	// 3. A pair left, hero right with a small print tucked under its corner.
	//  +--------------------------------+
	//  |  11111111      | HHHHHHHHHH    |
	//  |  11111111      | HHHHHHHHHH    |
	//  |  11111111      | HHHHHHHHHH    |
	//  |        2222222 | HHHHHHHHHH    |
	//  |        2222222 |         44444 |
	//  |        2222222 |         44444 |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots3[] = {
		{ -19.6f,  4.4f, 16.4f, 13.6f, MRAlbumLayout_Size::Medium, -4.5f, 0 },
		{  -9.6f, -6.2f, 14.6f, 10.4f, MRAlbumLayout_Size::Medium,  3.5f, 1 },
		{  13.2f,  3.4f, 20.4f, 16.0f, MRAlbumLayout_Size::Hero,    1.6f, 0 },
		{  24.0f, -6.8f, 10.4f,  8.6f, MRAlbumLayout_Size::Small,  -6.0f, 1 },
	};

	// 4. Hero high on the left with a small print at its foot; four scattered on the right.
	//  +--------------------------------+
	//  |  HHHHHHHHHHHH  |        4444   |
	//  |  HHHHHHHHHHHH  | 3333333 4444  |
	//  |  HHHHHHHHHHHH  | 3333333       |
	//  |  HHHHHHHHHHHH  | 3333333 5555  |
	//  |  HHHHHHHHHHHH  |         5555  |
	//  |          22222 |  66666  5555  |
	//  |          22222 |  66666        |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots4[] = {
		{ -16.0f,  3.6f, 24.6f, 16.0f, MRAlbumLayout_Size::Hero,    1.2f, 0 },
		{  -8.6f, -7.4f, 11.4f,  7.6f, MRAlbumLayout_Size::Small,  -6.0f, 1 },
		{   9.6f,  3.4f, 13.0f, 15.8f, MRAlbumLayout_Size::Medium, -3.5f, 0 },
		{  22.8f,  7.0f, 11.8f,  8.6f, MRAlbumLayout_Size::Small,   5.5f, 0 },
		{  23.0f, -3.8f, 11.4f,  9.6f, MRAlbumLayout_Size::Small,  -4.0f, 0 },
		{  10.6f, -7.8f, 13.6f,  7.2f, MRAlbumLayout_Size::Small,   3.0f, 0 },
	};

	// 5. Three left, hero right with two small prints down its outer side.
	//  +--------------------------------+
	//  |   111111       |           55  |
	//  |   111111 2222  | HHHHHHHHH 555 |
	//  |   111111 2222  | HHHHHHHHH     |
	//  |          2222  | HHHHHHHHH     |
	//  |    3333333     | HHHHHHHHH 666 |
	//  |    3333333     |           666 |
	//  |    3333333     |               |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots5[] = {
		{ -20.4f,  6.0f, 13.6f, 10.4f, MRAlbumLayout_Size::Small,   4.5f, 0 },
		{  -8.8f,  3.4f,  9.8f, 14.4f, MRAlbumLayout_Size::Small,  -5.5f, 0 },
		{ -17.2f, -6.4f, 16.4f,  9.6f, MRAlbumLayout_Size::Medium, -3.0f, 0 },
		{  11.2f,  1.8f, 18.0f, 19.4f, MRAlbumLayout_Size::Hero,   -1.8f, 0 },
		{  25.0f,  6.2f,  8.6f, 10.2f, MRAlbumLayout_Size::Small,   6.0f, 1 },
		{  24.6f, -5.4f,  9.4f, 10.6f, MRAlbumLayout_Size::Small,  -3.5f, 1 },
	};

	// 6. Hero left over two small prints; four loosely around the right page.
	//  +--------------------------------+
	//  |  HHHHHHHHHHHH  | 444444 5      |
	//  |  HHHHHHHHHHHH  | 444444 55555  |
	//  |  HHHHHHHHHHHH  | 444444 55555  |
	//  |  HHHHHHHHHHHH  |        55555  |
	//  |  HHHHHHHHHHHH  |   666   777   |
	//  |  22222 33333   |   666666 7777 |
	//  |  22222 33333   |  666666  777  |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots6[] = {
		{ -16.4f,  3.6f, 24.0f, 16.0f, MRAlbumLayout_Size::Hero,   -1.4f, 0 },
		{ -23.0f, -7.6f, 10.4f,  7.4f, MRAlbumLayout_Size::Small,   5.0f, 0 },
		{ -11.4f, -7.8f, 10.8f,  7.0f, MRAlbumLayout_Size::Small,  -4.0f, 0 },
		{   8.2f,  6.4f, 12.0f, 10.0f, MRAlbumLayout_Size::Small,   4.5f, 0 },
		{  21.8f,  4.6f, 13.0f, 10.0f, MRAlbumLayout_Size::Small,  -3.5f, 0 },
		{  11.8f, -6.8f, 13.6f,  8.8f, MRAlbumLayout_Size::Small,  -5.5f, 0 },
		{  24.2f, -6.0f, 10.4f, 10.4f, MRAlbumLayout_Size::Small,   6.0f, 1 },
	};

	// 7. Wandering seven: four on the left, the hero opens the right page above two more.
	//  +--------------------------------+
	//  |  111111  2222  |  HHHHHHHHHH   |
	//  |  111111 22222  |  HHHHHHHHHH   |
	//  |         22222  |  HHHHHHHHHH   |
	//  |  3333333       |  HHHHHHHHHH   |
	//  |  33333333 444  |         7777  |
	//  |  33333333 444  | 666666 77777  |
	//  |                | 666666 77777  |
	//  +--------------------------------+
	const FMemoryRoomAlbumTemplateSlot MRAlbumLayout_Slots7[] = {
		{ -22.4f,  6.6f, 11.6f,  9.4f, MRAlbumLayout_Size::Small,  -4.0f, 0 },
		{ -10.2f,  5.4f, 12.2f, 11.4f, MRAlbumLayout_Size::Small,   5.5f, 0 },
		{ -20.6f, -5.6f, 14.6f, 10.8f, MRAlbumLayout_Size::Medium,  3.0f, 0 },
		{  -7.4f, -7.2f,  9.0f,  7.8f, MRAlbumLayout_Size::Small,  -6.5f, 1 },
		{  14.0f,  5.0f, 20.0f, 13.0f, MRAlbumLayout_Size::Hero,    1.0f, 0 },
		{   8.4f, -7.0f, 11.2f,  8.6f, MRAlbumLayout_Size::Small,  -3.5f, 0 },
		{  21.8f, -6.8f, 13.0f,  9.2f, MRAlbumLayout_Size::Small,   5.0f, 1 },
	};

	const FMemoryRoomAlbumTemplate MRAlbumLayout_Templates[] = {
		{ TEXT("HeroLeftFourRight"),       MRAlbumLayout_Slots0, UE_ARRAY_COUNT(MRAlbumLayout_Slots0) },
		{ TEXT("FourLeftHeroRight"),       MRAlbumLayout_Slots1, UE_ARRAY_COUNT(MRAlbumLayout_Slots1) },
		{ TEXT("BigMomentLeft"),           MRAlbumLayout_Slots2, UE_ARRAY_COUNT(MRAlbumLayout_Slots2) },
		{ TEXT("PairLeftHeroRight"),       MRAlbumLayout_Slots3, UE_ARRAY_COUNT(MRAlbumLayout_Slots3) },
		{ TEXT("HeroTopLeftScatterRight"), MRAlbumLayout_Slots4, UE_ARRAY_COUNT(MRAlbumLayout_Slots4) },
		{ TEXT("ThreeLeftHeroRight"),      MRAlbumLayout_Slots5, UE_ARRAY_COUNT(MRAlbumLayout_Slots5) },
		{ TEXT("HeroLeftCrowdRight"),      MRAlbumLayout_Slots6, UE_ARRAY_COUNT(MRAlbumLayout_Slots6) },
		{ TEXT("WanderingSeven"),          MRAlbumLayout_Slots7, UE_ARRAY_COUNT(MRAlbumLayout_Slots7) },
	};
	constexpr int32 MRAlbumLayout_TemplateCount = UE_ARRAY_COUNT(MRAlbumLayout_Templates);

	// A small integer hash (murmur3 finaliser over a mixed pair): stable across platforms and runs.
	uint32 MRAlbumLayout_Hash(uint32 A, uint32 B)
	{
		uint32 H = A * 0x9E3779B1u;
		H ^= B + 0x7F4A7C15u + (H << 6) + (H >> 2);
		H ^= H >> 16;
		H *= 0x85EBCA6Bu;
		H ^= H >> 13;
		H *= 0xC2B2AE35u;
		H ^= H >> 16;
		return H;
	}

	// A value in [0, 1) from a hash.
	float MRAlbumLayout_Unit(uint32 Hash)
	{
		return static_cast<float>(Hash & 0x00FFFFFFu) / 16777216.0f;
	}

	// Salts so the per-photo jitter draws are independent of each other and of the template pick.
	constexpr uint32 MRAlbumLayout_SaltTemplate = 0x41424D31u;
	constexpr uint32 MRAlbumLayout_SaltRadius = 0x4A495452u;
	constexpr uint32 MRAlbumLayout_SaltAngle = 0x4A495441u;
	constexpr uint32 MRAlbumLayout_SaltRoll = 0x4A49524Cu;

	float MRAlbumLayout_AreaFraction(const FMemoryRoomAlbumSettings& Settings, EMemoryRoomAlbumSlotSize Size)
	{
		switch (Size)
		{
		case EMemoryRoomAlbumSlotSize::Hero: return Settings.HeroAreaFraction;
		case EMemoryRoomAlbumSlotSize::Medium: return Settings.MediumAreaFraction;
		default: return Settings.SmallAreaFraction;
		}
	}

	// -1 portrait, 1 landscape, 0 near square.
	int32 MRAlbumLayout_Orientation(float Aspect)
	{
		return Aspect >= 1.15f ? 1 : (Aspect <= 0.87f ? -1 : 0);
	}

	// Slot indices a spread with fewer photos than its template uses: the hero first, then the
	// others in order, returned in fill order. Only an album of 1-3 photos gets here.
	int32 MRAlbumLayout_PartialSlot(const FMemoryRoomAlbumTemplate& Template, int32 Count, int32 Which)
	{
		int32 HeroSlot = 0;
		for (int32 Slot = 0; Slot < Template.NumSlots; ++Slot)
		{
			if (Template.Slots[Slot].Size == EMemoryRoomAlbumSlotSize::Hero)
			{
				HeroSlot = Slot;
				break;
			}
		}
		// Chosen slots: the hero and the first Count-1 others, walked in slot order.
		int32 OthersToTake = Count - 1;
		int32 Seen = 0;
		for (int32 Slot = 0; Slot < Template.NumSlots; ++Slot)
		{
			bool bChosen = false;
			if (Slot == HeroSlot)
			{
				bChosen = true;
			}
			else if (OthersToTake > 0)
			{
				bChosen = true;
				--OthersToTake;
			}
			if (bChosen)
			{
				if (Seen == Which)
				{
					return Slot;
				}
				++Seen;
			}
		}
		return FMath::Clamp(Which, 0, Template.NumSlots - 1);
	}
}

int32 FMemoryRoomAlbumLayout::GetTemplateCount()
{
	return MRAlbumLayout_TemplateCount;
}

const FMemoryRoomAlbumTemplate& FMemoryRoomAlbumLayout::GetTemplate(int32 TemplateIndex)
{
	return MRAlbumLayout_Templates[FMath::Clamp(TemplateIndex, 0, MRAlbumLayout_TemplateCount - 1)];
}

FMemoryRoomAlbumPlacement FMemoryRoomAlbumLayout::ComputePlacement(const FMemoryRoomAlbumSettings& InSettings, int32 TemplateIndex,
	int32 SlotIndex, float Aspect, int32 PhotoIndex)
{
	const FMemoryRoomAlbumTemplate& Template = GetTemplate(TemplateIndex);
	const FMemoryRoomAlbumTemplateSlot& Slot = Template.Slots[FMath::Clamp(SlotIndex, 0, Template.NumSlots - 1)];

	const float PageW = FMath::Max(InSettings.PageWidthCm, 10.0f);
	const float PageH = FMath::Max(InSettings.PageHeightCm, 10.0f);
	const float ScaleU = PageW / MRAlbumLayout_ReferencePageWidth;
	const float ScaleV = PageH / MRAlbumLayout_ReferencePageHeight;
	const float Outer = FMath::Clamp(InSettings.OuterMarginCm, 0.0f, PageH * 0.25f);
	const float Gutter = FMath::Clamp(InSettings.GutterMarginCm, 0.0f, PageW * 0.25f);

	FMemoryRoomAlbumPlacement Out;
	Out.Template = FMath::Clamp(TemplateIndex, 0, MRAlbumLayout_TemplateCount - 1);
	Out.Slot = FMath::Clamp(SlotIndex, 0, Template.NumSlots - 1);
	Out.ZOrder = Slot.ZOrder;
	Out.NominalCentre = FVector2D(Slot.CentreU * ScaleU, Slot.CentreV * ScaleV);

	// Jitter: a point in a disc of radius MaxJitterCm (at most 1 cm), keyed on the photo.
	const uint32 Seed = static_cast<uint32>(InSettings.Seed);
	const uint32 Key = MRAlbumLayout_Hash(Seed, static_cast<uint32>(PhotoIndex));
	const float MaxJitter = FMath::Clamp(InSettings.MaxJitterCm, 0.0f, 1.0f);
	const float Radius = MaxJitter * FMath::Sqrt(MRAlbumLayout_Unit(MRAlbumLayout_Hash(Key, MRAlbumLayout_SaltRadius)));
	const float Angle = UE_TWO_PI * MRAlbumLayout_Unit(MRAlbumLayout_Hash(Key, MRAlbumLayout_SaltAngle));
	Out.Centre = Out.NominalCentre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;

	// Roll: the template's tilt nudged a little, kept inside its class's band and on its side.
	const float RollNudge = (MRAlbumLayout_Unit(MRAlbumLayout_Hash(Key, MRAlbumLayout_SaltRoll)) * 2.0f - 1.0f)
		* FMath::Clamp(InSettings.RollJitterDegrees, 0.0f, 2.0f);
	float Roll = Slot.RollDegrees + RollNudge;
	if (Slot.Size == EMemoryRoomAlbumSlotSize::Hero)
	{
		Roll = FMath::Clamp(Roll, -MRAlbumLayout_HeroMaxRoll, MRAlbumLayout_HeroMaxRoll);
	}
	else
	{
		const float Sign = Slot.RollDegrees < 0.0f ? -1.0f : 1.0f;
		Roll = Sign * FMath::Clamp(FMath::Abs(Roll), MRAlbumLayout_OtherMinRoll, MRAlbumLayout_OtherMaxRoll);
	}
	Out.RollDegrees = Roll;

	// Size: the class's area at the photo's shape, then shrunk until its rolled outline fits
	// both its box and the page inside the margins.
	const float MinAspect = FMath::Max(InSettings.MinAspect, 0.1f);
	const float MaxAspect = FMath::Max(InSettings.MaxAspect, MinAspect);
	const float SafeAspect = FMath::Clamp(Aspect > KINDA_SMALL_NUMBER ? Aspect : InSettings.DefaultAspect, MinAspect, MaxAspect);
	const float Area = FMath::Max(MRAlbumLayout_AreaFraction(InSettings, Slot.Size), 0.01f) * PageW * PageH;
	float Width = FMath::Sqrt(Area * SafeAspect);
	float Height = Width / SafeAspect;

	const float Cos = FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Roll)));
	const float Sin = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Roll)));
	const float HalfExtentU = 0.5f * (Width * Cos + Height * Sin);
	const float HalfExtentV = 0.5f * (Width * Sin + Height * Cos);

	const bool bRightPage = Out.NominalCentre.X >= 0.0f;
	const float PageMinU = bRightPage ? Gutter : -PageW + Outer;
	const float PageMaxU = bRightPage ? PageW - Outer : -Gutter;
	const float PageMinV = -0.5f * PageH + Outer;
	const float PageMaxV = 0.5f * PageH - Outer;
	const float CentreU = static_cast<float>(Out.Centre.X);
	const float CentreV = static_cast<float>(Out.Centre.Y);
	const float RoomU = FMath::Min3(0.5f * Slot.BoxWidth * ScaleU, CentreU - PageMinU, PageMaxU - CentreU);
	const float RoomV = FMath::Min3(0.5f * Slot.BoxHeight * ScaleV, CentreV - PageMinV, PageMaxV - CentreV);
	const float Fit = FMath::Clamp(FMath::Min3(1.0f, RoomU / HalfExtentU, RoomV / HalfExtentV), 0.0f, 1.0f);
	Width *= Fit;
	Height *= Fit;
	Out.Size = FVector2D(Width, Height);

	// Book space: X up the page (V), Y across the spread (U), Z out of the page. Resting flat, the
	// print's front (+X) faces out of the page and its top (+Z) points up the page; the roll turns
	// it about the page normal.
	Out.LocalLocation = FVector(Out.Centre.Y, Out.Centre.X,
		FMath::Max(InSettings.PageLiftCm, 0.0f) + FMath::Max(InSettings.ZStepCm, 0.0f) * static_cast<float>(FMath::Max(Slot.ZOrder, 0)));
	const FQuat Flat = FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::ForwardVector).ToQuat();
	Out.LocalRotation = FQuat(FVector::UpVector, FMath::DegreesToRadians(Roll)) * Flat;
	return Out;
}

void FMemoryRoomAlbumLayout::SetPhotoAspects(const TArray<float>& AspectRatios)
{
	Aspects = AspectRatios;
}

float FMemoryRoomAlbumLayout::GetAspect(int32 PhotoIndex) const
{
	if (Aspects.IsValidIndex(PhotoIndex) && Aspects[PhotoIndex] > KINDA_SMALL_NUMBER)
	{
		return Aspects[PhotoIndex];
	}
	return Settings.DefaultAspect;
}

int32 FMemoryRoomAlbumLayout::ChooseTemplate(int32 Spread, int32 FirstPhoto, int32 Remaining, int32 PreviousTemplate) const
{
	const int32 Start = static_cast<int32>(MRAlbumLayout_Hash(static_cast<uint32>(Settings.Seed) ^ MRAlbumLayout_SaltTemplate,
		static_cast<uint32>(Spread)) % static_cast<uint32>(MRAlbumLayout_TemplateCount));

	int32 Best = INDEX_NONE;
	float BestScore = TNumericLimits<float>::Max();
	for (int32 Step = 0; Step < MRAlbumLayout_TemplateCount; ++Step)
	{
		const int32 Candidate = (Start + Step) % MRAlbumLayout_TemplateCount;
		const FMemoryRoomAlbumTemplate& Template = MRAlbumLayout_Templates[Candidate];
		const int32 Left = Remaining - Template.NumSlots;
		// The spread must fit, and must not leave a last spread of 1-3 photos behind.
		if (Left < 0 || (Left > 0 && Left < MRAlbumLayout_MinPhotosPerSpread))
		{
			continue;
		}

		// A landscape photo in a tall box (or the reverse) shrinks badly; count those, the hero
		// twice. The same template twice in a row costs half a conflict.
		float Score = (Candidate == PreviousTemplate) ? 0.5f : 0.0f;
		for (int32 Slot = 0; Slot < Template.NumSlots; ++Slot)
		{
			const FMemoryRoomAlbumTemplateSlot& S = Template.Slots[Slot];
			const int32 BoxShape = MRAlbumLayout_Orientation(S.BoxWidth / FMath::Max(S.BoxHeight, 0.1f));
			const int32 PhotoShape = MRAlbumLayout_Orientation(GetAspect(FirstPhoto + Slot));
			if (BoxShape != 0 && PhotoShape != 0 && BoxShape != PhotoShape)
			{
				Score += (S.Size == EMemoryRoomAlbumSlotSize::Hero) ? 2.0f : 1.0f;
			}
		}
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	return Best;
}

void FMemoryRoomAlbumLayout::Rebuild(const TArray<float>& PhotoWidthsCm)
{
	const int32 Count = PhotoWidthsCm.Num();
	InputWidths = PhotoWidthsCm;
	Placements.Reset(Count);
	Placements.SetNum(Count);
	SpreadFirstPhoto.Reset();
	SpreadTemplate.Reset();

	int32 First = 0;
	int32 Previous = INDEX_NONE;
	while (First < Count)
	{
		const int32 Spread = SpreadTemplate.Num();
		const int32 Remaining = Count - First;

		int32 TemplateIndex = ChooseTemplate(Spread, First, Remaining, Previous);
		int32 Used = 0;
		bool bPartial = false;
		if (TemplateIndex == INDEX_NONE)
		{
			// Only an album of 1-3 photos: the smallest template, its hero first.
			bPartial = true;
			TemplateIndex = static_cast<int32>(MRAlbumLayout_Hash(static_cast<uint32>(Settings.Seed) ^ MRAlbumLayout_SaltTemplate, 0u)
				% static_cast<uint32>(MRAlbumLayout_TemplateCount));
			for (int32 Step = 0; Step < MRAlbumLayout_TemplateCount; ++Step)
			{
				const int32 Candidate = (TemplateIndex + Step) % MRAlbumLayout_TemplateCount;
				if (MRAlbumLayout_Templates[Candidate].NumSlots == MRAlbumLayout_MinPhotosPerSpread)
				{
					TemplateIndex = Candidate;
					break;
				}
			}
			Used = Remaining;
		}
		else
		{
			Used = MRAlbumLayout_Templates[TemplateIndex].NumSlots;
		}

		SpreadFirstPhoto.Add(First);
		SpreadTemplate.Add(TemplateIndex);
		const FMemoryRoomAlbumTemplate& Template = MRAlbumLayout_Templates[TemplateIndex];
		for (int32 Which = 0; Which < Used; ++Which)
		{
			const int32 PhotoIndex = First + Which;
			const int32 Slot = bPartial ? MRAlbumLayout_PartialSlot(Template, Used, Which) : Which;
			Placements[PhotoIndex] = ComputePlacement(Settings, TemplateIndex, Slot, GetAspect(PhotoIndex), PhotoIndex);
			Placements[PhotoIndex].Spread = Spread;
		}

		First += Used;
		Previous = TemplateIndex;
	}
	if (SpreadTemplate.Num() > 0)
	{
		SpreadFirstPhoto.Add(Count);
	}
}

int32 FMemoryRoomAlbumLayout::GetSpreadForPhoto(int32 PhotoIndex) const
{
	return Placements.IsValidIndex(PhotoIndex) ? Placements[PhotoIndex].Spread : INDEX_NONE;
}

void FMemoryRoomAlbumLayout::GetSpreadPhotoRange(int32 Spread, int32& OutFirst, int32& OutLast) const
{
	OutFirst = 0;
	OutLast = -1;
	if (Spread < 0 || Spread >= GetSpreadCount())
	{
		return;
	}
	OutFirst = SpreadFirstPhoto[Spread];
	OutLast = SpreadFirstPhoto[Spread + 1] - 1;
}

int32 FMemoryRoomAlbumLayout::GetTemplateForSpread(int32 Spread) const
{
	return SpreadTemplate.IsValidIndex(Spread) ? SpreadTemplate[Spread] : INDEX_NONE;
}

const FMemoryRoomAlbumPlacement* FMemoryRoomAlbumLayout::GetPlacement(int32 PhotoIndex) const
{
	return Placements.IsValidIndex(PhotoIndex) ? &Placements[PhotoIndex] : nullptr;
}

bool FMemoryRoomAlbumLayout::GetHomeLocal(int32 PhotoIndex, FTransform& OutLocal) const
{
	const FMemoryRoomAlbumPlacement* Placement = GetPlacement(PhotoIndex);
	if (!Placement)
	{
		return false;
	}
	OutLocal = FTransform(Placement->LocalRotation, Placement->LocalLocation);
	return true;
}

bool FMemoryRoomAlbumLayout::GetHomeWorld(int32 PhotoIndex, const FTransform& BookWorld, FTransform& OutWorld) const
{
	FTransform Local;
	if (!GetHomeLocal(PhotoIndex, Local))
	{
		return false;
	}
	OutWorld = Local * BookWorld;
	return true;
}

float FMemoryRoomAlbumLayout::GetLeafAngleDegrees(float Scroll)
{
	const float Safe = FMath::Max(Scroll, 0.0f);
	return (Safe - FMath::FloorToFloat(Safe)) * 180.0f;
}

bool FMemoryRoomAlbumLayout::EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const
{
	OutSlot = FMemoryRoomLayoutSlot();
	const FMemoryRoomAlbumPlacement* Placement = GetPlacement(PhotoIndex);
	const int32 SpreadCount = GetSpreadCount();
	if (!Placement || SpreadCount <= 0)
	{
		return false;
	}

	const float Clamped = FMath::Clamp(Scroll, 0.0f, static_cast<float>(SpreadCount - 1));
	const int32 Low = FMath::FloorToInt(Clamped);
	const float Turn = Clamped - static_cast<float>(Low);
	const bool bTurning = Turn > KINDA_SMALL_NUMBER;
	const int32 High = bTurning ? FMath::Min(Low + 1, SpreadCount - 1) : Low;
	if (Placement->Spread != Low && Placement->Spread != High)
	{
		return false;
	}

	FVector Location = Placement->LocalLocation;
	FQuat Rotation = Placement->LocalRotation;
	if (bTurning)
	{
		// The leaf turns about the spine (book +X): spread Low's right page rises from 0 to 180
		// degrees, and spread High's left page is its back, from -180 (face down on the right) to 0.
		const bool bRightPage = Placement->Centre.X >= 0.0f;
		float LeafDegrees = 0.0f;
		if (Placement->Spread == Low && bRightPage)
		{
			LeafDegrees = Turn * 180.0f;
		}
		else if (Placement->Spread == High && !bRightPage)
		{
			LeafDegrees = Turn * 180.0f - 180.0f;
		}
		if (LeafDegrees != 0.0f)
		{
			const FQuat Leaf(FVector::ForwardVector, FMath::DegreesToRadians(LeafDegrees));
			Location = Leaf.RotateVector(Location);
			Rotation = Leaf * Rotation;
		}
	}

	OutSlot.Location = Location;
	OutSlot.Rotation = Rotation.Rotator();
	const float InputWidth = InputWidths.IsValidIndex(PhotoIndex) ? FMath::Max(InputWidths[PhotoIndex], 1.0f) : 1.0f;
	OutSlot.ScaleMultiplier = static_cast<float>(Placement->Size.X) / InputWidth;
	OutSlot.Opacity = 1.0f;
	OutSlot.BlurAmount = 0.0f;
	OutSlot.bVisible = true;
	// A print on a moving page cannot be picked.
	OutSlot.bInteractive = !bTurning;
	return true;
}

void FMemoryRoomAlbumLayout::GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const
{
	OutFirst = 0;
	OutLast = -1;
	const int32 SpreadCount = GetSpreadCount();
	if (SpreadCount <= 0)
	{
		return;
	}
	const float Clamped = FMath::Clamp(Scroll, 0.0f, static_cast<float>(SpreadCount - 1));
	const int32 Low = FMath::FloorToInt(Clamped);
	const bool bTurning = (Clamped - static_cast<float>(Low)) > KINDA_SMALL_NUMBER;
	const int32 High = bTurning ? FMath::Min(Low + 1, SpreadCount - 1) : Low;
	OutFirst = SpreadFirstPhoto[Low];
	OutLast = SpreadFirstPhoto[High + 1] - 1;
}

void FMemoryRoomAlbumLayout::GetPrefetchRange(float Scroll, int32& OutFirst, int32& OutLast) const
{
	OutFirst = 0;
	OutLast = -1;
	const int32 SpreadCount = GetSpreadCount();
	if (SpreadCount <= 0)
	{
		return;
	}
	const float Clamped = FMath::Clamp(Scroll, 0.0f, static_cast<float>(SpreadCount - 1));
	const int32 Low = FMath::Max(FMath::FloorToInt(Clamped) - 1, 0);
	const int32 High = FMath::Min(FMath::CeilToInt(Clamped) + 1, SpreadCount - 1);
	OutFirst = SpreadFirstPhoto[Low];
	OutLast = SpreadFirstPhoto[High + 1] - 1;
}

void FMemoryRoomAlbumLayout::GetScrollLimits(float& OutMin, float& OutMax) const
{
	OutMin = 0.0f;
	OutMax = static_cast<float>(FMath::Max(GetSpreadCount() - 1, 0));
}

FTransform FMemoryRoomAlbumLayout::MakeBookTransform(const FTransform& EyeWorld, const FMemoryRoomAlbumSettings& InSettings)
{
	// Only the eye's yaw counts, so a nod does not tip the book.
	const float Yaw = EyeWorld.Rotator().Yaw;
	const FRotator Facing(0.0f, Yaw, 0.0f);
	const FVector Forward = Facing.Vector();
	const FVector Origin = EyeWorld.GetLocation() + Forward * InSettings.BookForwardCm - FVector::UpVector * InSettings.BookBelowEyeCm;
	// Positive pitch raises the far edge (book +X), so the page normal leans toward the player.
	const FRotator BookRotation(/*Pitch*/ InSettings.BookTiltDegrees, /*Yaw*/ Yaw, /*Roll*/ 0.0f);
	return FTransform(BookRotation, Origin);
}

// Fill out your copyright notice in the Description page of Project Settings.

#include "MemoryPhotoActor.h"
#include "MemoryRoom.h"

#include "Async/Async.h"
#include "Components/SceneComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Interaction/MemoryRoomThrowView.h"
#include "Feedback/MemoryRoomFeedbackSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Print/MemoryRoomPrintMotion.h"
#include "TimerManager.h"
#include "ImageUtils.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MemoryRoomThemeAsset.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
const TCHAR* LexToString(EMemoryPhotoOrientation Orientation)
{
	switch (Orientation)
	{
	case EMemoryPhotoOrientation::Portrait:
		return TEXT("Portrait");
	case EMemoryPhotoOrientation::Landscape:
		return TEXT("Landscape");
	case EMemoryPhotoOrientation::Square:
		return TEXT("Square");
	default:
		return TEXT("Unknown");
	}
}

uint16 ReadExifUInt16(const uint8* Data, int64 Size, int64 Offset, bool bLittleEndian)
{
	if (Offset < 0 || Offset + 1 >= Size)
	{
		return 0;
	}

	return bLittleEndian
		? static_cast<uint16>(Data[Offset] | (Data[Offset + 1] << 8))
		: static_cast<uint16>((Data[Offset] << 8) | Data[Offset + 1]);
}

uint32 ReadExifUInt32(const uint8* Data, int64 Size, int64 Offset, bool bLittleEndian)
{
	if (Offset < 0 || Offset + 3 >= Size)
	{
		return 0;
	}

	return bLittleEndian
		? static_cast<uint32>(Data[Offset] | (Data[Offset + 1] << 8) | (Data[Offset + 2] << 16) | (Data[Offset + 3] << 24))
		: static_cast<uint32>((Data[Offset] << 24) | (Data[Offset + 1] << 16) | (Data[Offset + 2] << 8) | Data[Offset + 3]);
}

int32 ReadJpegExifOrientation(const TArray<uint8>& CompressedFileData)
{
	const uint8* Data = CompressedFileData.GetData();
	const int64 Size = CompressedFileData.Num();
	if (Size < 4 || Data[0] != 0xFF || Data[1] != 0xD8)
	{
		return 1;
	}

	int64 Offset = 2;
	while (Offset + 4 <= Size)
	{
		if (Data[Offset] != 0xFF)
		{
			break;
		}

		while (Offset < Size && Data[Offset] == 0xFF)
		{
			++Offset;
		}
		if (Offset >= Size)
		{
			break;
		}

		const uint8 Marker = Data[Offset++];
		if (Marker == 0xDA || Marker == 0xD9)
		{
			break;
		}
		if (Offset + 2 > Size)
		{
			break;
		}

		const uint16 SegmentLength = static_cast<uint16>((Data[Offset] << 8) | Data[Offset + 1]);
		Offset += 2;
		if (SegmentLength < 2 || Offset + SegmentLength - 2 > Size)
		{
			break;
		}

		const int64 SegmentStart = Offset;
		const int64 SegmentSize = SegmentLength - 2;
		if (Marker == 0xE1 && SegmentSize >= 14 && FMemory::Memcmp(Data + SegmentStart, "Exif\0\0", 6) == 0)
		{
			const int64 TiffStart = SegmentStart + 6;
			const bool bLittleEndian = Data[TiffStart] == 'I' && Data[TiffStart + 1] == 'I';
			const bool bBigEndian = Data[TiffStart] == 'M' && Data[TiffStart + 1] == 'M';
			if (!bLittleEndian && !bBigEndian)
			{
				return 1;
			}

			if (ReadExifUInt16(Data, Size, TiffStart + 2, bLittleEndian) != 42)
			{
				return 1;
			}

			const uint32 FirstIfdOffset = ReadExifUInt32(Data, Size, TiffStart + 4, bLittleEndian);
			const int64 IfdStart = TiffStart + FirstIfdOffset;
			const uint16 EntryCount = ReadExifUInt16(Data, Size, IfdStart, bLittleEndian);
			for (uint16 EntryIndex = 0; EntryIndex < EntryCount; ++EntryIndex)
			{
				const int64 EntryOffset = IfdStart + 2 + static_cast<int64>(EntryIndex) * 12;
				if (EntryOffset + 12 > Size)
				{
					break;
				}

				const uint16 Tag = ReadExifUInt16(Data, Size, EntryOffset, bLittleEndian);
				if (Tag == 0x0112)
				{
					const uint16 Type = ReadExifUInt16(Data, Size, EntryOffset + 2, bLittleEndian);
					const uint32 Count = ReadExifUInt32(Data, Size, EntryOffset + 4, bLittleEndian);
					if (Type == 3 && Count >= 1)
					{
						const int32 Orientation = ReadExifUInt16(Data, Size, EntryOffset + 8, bLittleEndian);
						return Orientation >= 1 && Orientation <= 8 ? Orientation : 1;
					}
					return 1;
				}
			}
			return 1;
		}

		Offset += SegmentSize;
	}

	return 1;
}

void ApplyExifOrientationToPixels(const TArray<FColor>& SourcePixels, int32 SourceWidth, int32 SourceHeight, int32 Orientation, TArray<FColor>& OutPixels, int32& OutWidth, int32& OutHeight)
{
	OutWidth = SourceWidth;
	OutHeight = SourceHeight;
	if (SourceWidth <= 0 || SourceHeight <= 0 || SourcePixels.Num() != SourceWidth * SourceHeight)
	{
		OutPixels = SourcePixels;
		return;
	}

	if (Orientation < 2 || Orientation > 8)
	{
		OutPixels = SourcePixels;
		return;
	}

	const bool bSwapsAxes = Orientation >= 5 && Orientation <= 8;
	OutWidth = bSwapsAxes ? SourceHeight : SourceWidth;
	OutHeight = bSwapsAxes ? SourceWidth : SourceHeight;
	OutPixels.SetNumUninitialized(OutWidth * OutHeight);

	for (int32 Y = 0; Y < SourceHeight; ++Y)
	{
		for (int32 X = 0; X < SourceWidth; ++X)
		{
			int32 DestX = X;
			int32 DestY = Y;
			switch (Orientation)
			{
			case 2: DestX = SourceWidth - 1 - X; DestY = Y; break;
			case 3: DestX = SourceWidth - 1 - X; DestY = SourceHeight - 1 - Y; break;
			case 4: DestX = X; DestY = SourceHeight - 1 - Y; break;
			case 5: DestX = Y; DestY = X; break;
			case 6: DestX = SourceHeight - 1 - Y; DestY = X; break;
			case 7: DestX = SourceHeight - 1 - Y; DestY = SourceWidth - 1 - X; break;
			case 8: DestX = Y; DestY = SourceWidth - 1 - X; break;
			default: break;
			}

			OutPixels[DestY * OutWidth + DestX] = SourcePixels[Y * SourceWidth + X];
		}
	}
}

// Mean colour of the image, sampled rather than summed. A photo's average is what the
// light it casts should look like, and every 17th pixel is more than enough to find it.
FLinearColor ComputeAveragePhotoColor(const TArray<FColor>& Pixels)
{
	if (Pixels.Num() <= 0)
	{
		return FLinearColor::White;
	}

	const int32 Stride = FMath::Max(Pixels.Num() / 4096, 1);
	double SumR = 0.0, SumG = 0.0, SumB = 0.0;
	int32 SampleCount = 0;
	for (int32 Index = 0; Index < Pixels.Num(); Index += Stride)
	{
		const FLinearColor Linear = FLinearColor(Pixels[Index]);
		SumR += Linear.R;
		SumG += Linear.G;
		SumB += Linear.B;
		++SampleCount;
	}

	if (SampleCount <= 0)
	{
		return FLinearColor::White;
	}

	FLinearColor Average(static_cast<float>(SumR / SampleCount), static_cast<float>(SumG / SampleCount), static_cast<float>(SumB / SampleCount), 1.0f);

	// Normalise so a dark photo still casts light, just in its own hue rather than dimly.
	const float Peak = FMath::Max3(Average.R, FMath::Max(Average.G, 0.0001f), Average.B);
	if (Peak > KINDA_SMALL_NUMBER)
	{
		Average.R /= Peak;
		Average.G /= Peak;
		Average.B /= Peak;
	}
	return Average;
}

// Reads just enough of the file to learn the image size. Decoding a whole JPEG only to
// find its aspect ratio was costing ~180ms per photo on the game thread at startup.
bool ReadImageDimensionsFromFile(const FString& NormalizedFilePath, int32& OutWidth, int32& OutHeight)
{
	OutWidth = 0;
	OutHeight = 0;

	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*NormalizedFilePath));
	if (!Reader)
	{
		return false;
	}

	// Headers live near the front, but a large embedded EXIF thumbnail can push the JPEG
	// frame header back a long way, so allow a generous prefix.
	const int64 BytesToRead = FMath::Min(Reader->TotalSize(), static_cast<int64>(256 * 1024));
	if (BytesToRead < 16)
	{
		return false;
	}

	TArray<uint8> Header;
	Header.SetNumUninitialized(static_cast<int32>(BytesToRead));
	Reader->Serialize(Header.GetData(), BytesToRead);
	Reader->Close();

	const uint8* Data = Header.GetData();
	const int64 Size = Header.Num();

	// PNG: IHDR always sits at a fixed offset, width then height, big endian.
	if (Size >= 24 && Data[0] == 0x89 && Data[1] == 'P' && Data[2] == 'N' && Data[3] == 'G')
	{
		OutWidth = static_cast<int32>((Data[16] << 24) | (Data[17] << 16) | (Data[18] << 8) | Data[19]);
		OutHeight = static_cast<int32>((Data[20] << 24) | (Data[21] << 16) | (Data[22] << 8) | Data[23]);
		return OutWidth > 0 && OutHeight > 0;
	}

	// JPEG: walk the marker segments looking for a start-of-frame, which carries the size.
	if (Size >= 4 && Data[0] == 0xFF && Data[1] == 0xD8)
	{
		int64 Offset = 2;
		while (Offset + 4 <= Size)
		{
			if (Data[Offset] != 0xFF)
			{
				break;
			}
			while (Offset < Size && Data[Offset] == 0xFF)
			{
				++Offset;
			}
			if (Offset >= Size)
			{
				break;
			}

			const uint8 Marker = Data[Offset++];
			// Start of scan or end of image: pixel data from here, no header left to find.
			if (Marker == 0xDA || Marker == 0xD9)
			{
				break;
			}
			if (Offset + 2 > Size)
			{
				break;
			}

			const int32 SegmentLength = (Data[Offset] << 8) | Data[Offset + 1];
			if (SegmentLength < 2)
			{
				break;
			}

			// SOF0-SOF15 carry the frame size, except DHT/JPG/DAC which share the range.
			const bool bIsStartOfFrame = Marker >= 0xC0 && Marker <= 0xCF && Marker != 0xC4 && Marker != 0xC8 && Marker != 0xCC;
			if (bIsStartOfFrame && Offset + 7 < Size)
			{
				OutHeight = (Data[Offset + 3] << 8) | Data[Offset + 4];
				OutWidth = (Data[Offset + 5] << 8) | Data[Offset + 6];
				break;
			}

			Offset += SegmentLength;
		}

		if (OutWidth > 0 && OutHeight > 0)
		{
			// Rotated photos report their pre-rotation size, so swap to match how it displays.
			const int32 Orientation = ReadJpegExifOrientation(Header);
			if (Orientation >= 5 && Orientation <= 8)
			{
				Swap(OutWidth, OutHeight);
			}
			return true;
		}
	}

	return false;
}

bool DecodePhotoImageFromFile(const FString& NormalizedFilePath, int32 MaximumRuntimeTextureDimension, TArray<FColor>& OutPixels, int32& OutWidth, int32& OutHeight)
{
	TArray<uint8> CompressedFileData;
	if (!FFileHelper::LoadFileToArray(CompressedFileData, *NormalizedFilePath) || CompressedFileData.Num() == 0)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("failed to read runtime image file: %s"), *NormalizedFilePath);
		return false;
	}

	const FString Extension = FPaths::GetExtension(NormalizedFilePath, false).ToLower();
	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	EImageFormat ImageFormat = ImageWrapperModule.DetectImageFormat(CompressedFileData.GetData(), CompressedFileData.Num());
	if (ImageFormat == EImageFormat::Invalid)
	{
		ImageFormat = Extension == TEXT("png") ? EImageFormat::PNG : EImageFormat::JPEG;
	}

	if (ImageFormat != EImageFormat::PNG && ImageFormat != EImageFormat::JPEG)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("detected unsupported runtime image format for: %s"), *NormalizedFilePath);
		return false;
	}

	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(ImageFormat);
	if (!ImageWrapper.IsValid() || !ImageWrapper->SetCompressed(CompressedFileData.GetData(), CompressedFileData.Num()))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("failed to parse compressed image data: %s"), *NormalizedFilePath);
		return false;
	}

	TArray64<uint8> RawPixelData;
	if (!ImageWrapper->GetRaw(ERGBFormat::BGRA, 8, RawPixelData) || RawPixelData.Num() == 0)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("failed to decode image pixels: %s"), *NormalizedFilePath);
		return false;
	}

	const int32 ImageWidth = ImageWrapper->GetWidth();
	const int32 ImageHeight = ImageWrapper->GetHeight();
	if (ImageWidth <= 0 || ImageHeight <= 0)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("decoded invalid image dimensions for: %s"), *NormalizedFilePath);
		return false;
	}

	const int64 SourcePixelCount = static_cast<int64>(ImageWidth) * static_cast<int64>(ImageHeight);
	if (RawPixelData.Num() != SourcePixelCount * sizeof(FColor))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("decoded unexpected pixel data size for: %s"), *NormalizedFilePath);
		return false;
	}

	TArray<FColor> SourcePixels;
	SourcePixels.SetNumUninitialized(static_cast<int32>(SourcePixelCount));
	FMemory::Memcpy(SourcePixels.GetData(), RawPixelData.GetData(), RawPixelData.Num());

	const int32 ExifOrientation = ImageFormat == EImageFormat::JPEG ? ReadJpegExifOrientation(CompressedFileData) : 1;
	int32 OrientedImageWidth = ImageWidth;
	int32 OrientedImageHeight = ImageHeight;
	TArray<FColor> OrientedPixels;
	ApplyExifOrientationToPixels(SourcePixels, ImageWidth, ImageHeight, ExifOrientation, OrientedPixels, OrientedImageWidth, OrientedImageHeight);

	int32 RuntimeImageWidth = OrientedImageWidth;
	int32 RuntimeImageHeight = OrientedImageHeight;
	TArray<FColor> RuntimePixels;
	const int32 SafeMaximumDimension = FMath::Max(MaximumRuntimeTextureDimension, 1);
	const int32 LargestSourceDimension = FMath::Max(OrientedImageWidth, OrientedImageHeight);
	if (LargestSourceDimension > SafeMaximumDimension)
	{
		const float Scale = static_cast<float>(SafeMaximumDimension) / static_cast<float>(LargestSourceDimension);
		RuntimeImageWidth = FMath::Max(1, FMath::RoundToInt(static_cast<float>(OrientedImageWidth) * Scale));
		RuntimeImageHeight = FMath::Max(1, FMath::RoundToInt(static_cast<float>(OrientedImageHeight) * Scale));
		RuntimePixels.SetNumUninitialized(RuntimeImageWidth * RuntimeImageHeight);
		FImageUtils::ImageResize(OrientedImageWidth, OrientedImageHeight, OrientedPixels, RuntimeImageWidth, RuntimeImageHeight, RuntimePixels, false);
	}
	else
	{
		RuntimePixels = MoveTemp(OrientedPixels);
	}

	OutPixels = MoveTemp(RuntimePixels);
	OutWidth = RuntimeImageWidth;
	OutHeight = RuntimeImageHeight;
	return true;
}
}

// ---- The print (overnight T7) ----
// A photo is a physical print: the photo quad sits on a paper sheet (a thin cube, larger than the
// photo by the border), a back face of paper colour carries a pencilled date, and the print owns
// its flip, held follow, return flight, settle and hang sway (maths in Print/MemoryRoomPrintMotion).

static TAutoConsoleVariable<int32> CVarMRPhotoPrint_Enabled(
	TEXT("mr.Print.Enabled"),
	1,
	TEXT("1 = photos are physical prints (paper border, thickness, back, flip, held follow, return flight, hang sway).\n")
	TEXT("0 = the bare photo as before. Read when a photo begins play; the print API falls through to the old behaviour at 0."),
	ECVF_Default);

namespace
{
	// The photo sits this far (world cm) in front of the paper; the back face sits the same
	// distance behind the sheet, the pencil date twice that.
	constexpr float MRPhotoPrint_ProudCm = 0.02f;
	// Pencilled date: world height and colour (#5E5850, soft graphite).
	constexpr float MRPhotoPrint_DateWorldCm = 1.4f;
	// Below this bottom border (world cm) the date does not fit and is not drawn.
	constexpr float MRPhotoPrint_DateMinBorderCm = 2.0f;
	// Edge grip (interaction.md 2.1): in from the bottom edge, offset toward the thumb.
	constexpr float MRPhotoPrint_GripInsetCm = 1.5f;
	constexpr float MRPhotoPrint_GripThumbFraction = 0.30f;
	// Return: a 500 ms arc then a 120 ms drop into the slot; the arc shrinks if PrintReturnSeconds is shorter.
	constexpr float MRPhotoPrint_ReturnDropSeconds = 0.12f;
	constexpr float MRPhotoPrint_ReturnArcMaxSeconds = 0.5f;
	// At least this long between two self-flips (texture arrivals) anywhere (artist: 120 ms).
	constexpr double MRPhotoPrint_AutoFlipSpacingSeconds = 0.12;
	// Opaque paper cannot fade with the photo, so it hides below this viewing-window opacity.
	constexpr float MRPhotoPrint_PaperMinOpacity = 0.5f;
	// Hanging prints only wake for a gust within this distance of the camera.
	constexpr float MRPhotoPrint_SwayWakeDistanceCm = 1500.0f;
	// Look-ahead for the next gust passing a print.
	constexpr float MRPhotoPrint_GustSearchSeconds = 20.0f;
	constexpr float MRPhotoPrint_GustSearchStepSeconds = 0.1f;
	// Gust gain above this means the print should be moving.
	constexpr float MRPhotoPrint_GustAwakeGain = 1.002f;
	// A kicked swing is treated as still moving for this share past ImpulseSettleSeconds.
	constexpr float MRPhotoPrint_SwingAwakeFactor = 1.25f;

	// World time of the latest self-flip slot handed out (shared by every print).
	double MRPhotoPrint_LastAutoFlipTime = -1.0;
	// The world that slot time belongs to: a new play session restarts world time near zero.
	TWeakObjectPtr<const UWorld> MRRevealFix_AutoFlipWorld;

	bool MRPhotoPrint_IsEnabled()
	{
		return CVarMRPhotoPrint_Enabled.GetValueOnGameThread() != 0;
	}
}

struct FMemoryPhotoPrintMotionState
{
	FMRPrintFollower Follower;
	FMRPrintFlip Flip;
	FMRPrintSettle Settle;
	FMRPrintReturnFlight Flight;
	FMRPrintHangSway Sway;
	FMRPrintHangPose HangPose;

	bool bPaperReady = false;
	bool bHasLayout = false;
	// A size change that arrived while the back showed; applied at the next edge-on moment.
	bool bLayoutPending = false;

	// Paper geometry in the actor's local space, as at angle 0 (face up).
	FVector PhotoBaseLocation = FVector::ZeroVector;
	FQuat PhotoBaseRotation = FQuat::Identity;
	FVector WidthAxis = FVector::ForwardVector;
	FVector UpAxis = FVector::UpVector;
	FVector NormalAxis = FVector::RightVector;
	FVector SheetCentre = FVector::ZeroVector;
	FQuat SheetRotation = FQuat::Identity;
	FVector BackLocation = FVector::ZeroVector;
	FQuat BackRotation = FQuat::Identity;
	FVector TextLocation = FVector::ZeroVector;
	FQuat TextRotation = FQuat::Identity;
	FVector TopEdgeCentre = FVector::ZeroVector;
	float SheetWidth = 0.0f;
	float SheetHeight = 0.0f;
	float ThicknessLocal = 0.0f;
	float ProudLocal = 0.0f;
	float LocalPerWorldCm = 1.0f;
	bool bDateFits = false;
	// Which way along the photo mesh's Y is image-up (+1 / -1), once known.
	float UpSign = 1.0f;
	bool bUpResolved = false;

	// Inputs of the last layout, to skip work when nothing moved.
	float KeyPhotoWidth = -1.0f;
	float KeyPhotoHeight = -1.0f;
	float KeyBorder = -1.0f;
	float KeyBottom = -1.0f;
	float KeyThickness = -1.0f;
	float KeyScale = -1.0f;

	float DisplayAngle = 0.0f;
	float AppliedAngle = -1.0f;
	bool bBackShowing = false;
	bool bPaperHiddenByOpacity = false;

	bool bHomeSet = false;
	float GraceRemaining = 0.0f;
	double PendingAutoFlipAt = -1.0;
	FVector HeldScale = FVector::OneVector;
	// -1 unknown, 0 the photo material has no FlexAmount, 1 it has.
	int8 FlexParamState = -1;

	bool bSwayInitialized = false;
	int32 SwaySeed = INDEX_NONE;
	bool bHangAwake = false;
	double SwingQuietAt = -1.0;
	float AlongLineCm = 0.0f;
	FTimerHandle GustTimer;

	static FMemoryPhotoPrintMotionState* Active(const AMemoryPhotoActor& Actor)
	{
		FMemoryPhotoPrintMotionState* State = Actor.PrintMotion.Get();
		return State && State->bPaperReady && MRPhotoPrint_IsEnabled() ? State : nullptr;
	}

	static double GetNow(const AMemoryPhotoActor& Actor)
	{
		const UWorld* World = Actor.GetWorld();
		return World ? World->GetTimeSeconds() : 0.0;
	}

	static bool GetCameraLocation(const AMemoryPhotoActor& Actor, FVector& OutLocation)
	{
		const UWorld* World = Actor.GetWorld();
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		if (!Controller || !Controller->PlayerCameraManager)
		{
			return false;
		}
		OutLocation = Controller->PlayerCameraManager->GetCameraLocation();
		return true;
	}

	static void PlayFeedback(AMemoryPhotoActor& Actor, EMemoryRoomFeedback Event)
	{
		if (UMemoryRoomFeedbackSubsystem* Bus = UMemoryRoomFeedbackSubsystem::Get(&Actor))
		{
			FMemoryRoomFeedbackContext Context;
			Context.Location = Actor.GetActorLocation();
			Bus->Play(Event, Context);
		}
	}

	static void ApplyConfigs(AMemoryPhotoActor& Actor, FMemoryPhotoPrintMotionState& State)
	{
		State.Flip.Config.ToFaceSeconds = FMath::Max(Actor.PrintFlipSeconds, 0.05f);
		State.Flip.Config.ToBackSeconds = FMath::Max(Actor.PrintFlipToBackSeconds, 0.05f);

		FMRPrintSettleConfig& Settle = State.Settle.Config;
		Settle.Seconds = FMath::Max(Actor.SettleSeconds, 0.0f);
		Settle.OvershootFraction = FMath::Max(Actor.SettleOvershootFraction, 0.0f);
		Settle.DropCm = FMath::Max(Actor.SettleDropCm, 0.0f);
		Settle.RotationDegrees = FMath::Max(Actor.SettleRotationDegrees, 0.0f);
		Settle.RotationAxisLocal = State.WidthAxis;

		FMRPrintReturnConfig& Return = State.Flight.Config;
		Return.DropSeconds = MRPhotoPrint_ReturnDropSeconds;
		Return.ArcSeconds = FMath::Clamp(Actor.PrintReturnSeconds - MRPhotoPrint_ReturnDropSeconds, 0.05f, MRPhotoPrint_ReturnArcMaxSeconds);

		State.Sway.Config.MaxDegrees = FMath::Clamp(Actor.HangSwayMaxDegrees, 0.0f, 8.0f);

		FMRPrintFollowerConfig& Follow = State.Follower.Config;
		Follow.PositionHalfLifeSeconds = Actor.FollowPositionHalfLifeSeconds;
		Follow.RotationHalfLifeSeconds = Actor.FollowRotationHalfLifeSeconds;
		Follow.MaxLagCm = Actor.FollowMaxLagCm;
		Follow.SnapDistanceCm = Actor.FollowSnapDistanceCm;
		Follow.EyeTiltBlend = Actor.EyeTiltBlend;
		Follow.EyeTiltMaxDegrees = Actor.EyeTiltMaxDegrees;
		Follow.FrontAxisLocal = State.NormalAxis;
		Follow.UpAxisLocal = State.UpAxis;
	}

	static bool CreatePaper(AMemoryPhotoActor& Actor)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		if (!Cube || !Plane || !Actor.SceneRoot)
		{
			UE_LOG(LogMemoryRoom, Warning, TEXT("%s: print paper meshes missing; the photo stays bare."), *Actor.GetName());
			return false;
		}
		UMaterialInterface* PaperBase = Actor.PrintPaperMaterial
			? Actor.PrintPaperMaterial.Get()
			: LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

		auto MakeMesh = [&Actor, PaperBase](const TCHAR* Name, UStaticMesh* Mesh, const FLinearColor& Color) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(&Actor, Name);
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetStaticMesh(Mesh);
			Component->SetupAttachment(Actor.SceneRoot);
			// Paper never takes part in collision or traces: hit-testing stays on PhotoMesh as today.
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Component->SetGenerateOverlapEvents(false);
			Component->SetCanEverAffectNavigation(false);
			Component->SetCastShadow(false);
			if (PaperBase)
			{
				if (UMaterialInstanceDynamic* Paper = UMaterialInstanceDynamic::Create(PaperBase, &Actor))
				{
					// BasicShapeMaterial reads Color; a custom paper material may use either other name.
					Paper->SetVectorParameterValue(TEXT("Color"), Color);
					Paper->SetVectorParameterValue(TEXT("BaseColor"), Color);
					Paper->SetVectorParameterValue(TEXT("Tint"), Color);
					Paper->SetScalarParameterValue(TEXT("Roughness"), Actor.PrintBackRoughness);
					Component->SetMaterial(0, Paper);
				}
			}
			Component->RegisterComponent();
			Actor.AddInstanceComponent(Component);
			return Component;
		};

		// The sheet: front border, edges and the sheet's own back in one draw.
		Actor.PrintEdgeMesh = MakeMesh(TEXT("PrintSheet"), Cube, Actor.PrintBorderColor);
		// The paper back, a hair behind the sheet, in back colour.
		Actor.PrintBackMesh = MakeMesh(TEXT("PrintBack"), Plane, Actor.PrintBackColor);

		UTextRenderComponent* DateTextComponent = NewObject<UTextRenderComponent>(&Actor, TEXT("PrintBackDate"));
		DateTextComponent->SetMobility(EComponentMobility::Movable);
		DateTextComponent->SetupAttachment(Actor.SceneRoot);
		DateTextComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DateTextComponent->SetGenerateOverlapEvents(false);
		DateTextComponent->SetCastShadow(false);
		DateTextComponent->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
		DateTextComponent->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
		DateTextComponent->SetTextRenderColor(FColor(0x5E, 0x58, 0x50));
		DateTextComponent->SetVisibility(false);
		DateTextComponent->RegisterComponent();
		Actor.AddInstanceComponent(DateTextComponent);
		Actor.PrintBackDateText = DateTextComponent;
		return Actor.PrintEdgeMesh && Actor.PrintBackMesh;
	}

	static void BeginPlay(AMemoryPhotoActor& Actor)
	{
		if (!MRPhotoPrint_IsEnabled() || !Actor.PhotoMesh)
		{
			return;
		}
		Actor.PrintMotion = MakePimpl<FMemoryPhotoPrintMotionState>();
		FMemoryPhotoPrintMotionState& State = *Actor.PrintMotion;
		State.PhotoBaseLocation = Actor.PhotoMesh->GetRelativeLocation();
		State.PhotoBaseRotation = Actor.PhotoMesh->GetRelativeRotation().Quaternion();
		if (!CreatePaper(Actor))
		{
			Actor.PrintMotion.Reset();
			return;
		}
		State.bPaperReady = true;
		LayoutPaper(Actor, true);
		ApplyConfigs(Actor, State);
		UpdateBackText(Actor);
	}

	// Turns every print part to Angle about the vertical axis through the sheet's centre.
	static void ApplyFlipAngle(AMemoryPhotoActor& Actor, FMemoryPhotoPrintMotionState& State, float Angle, bool bForce)
	{
		if (!bForce && Angle == State.AppliedAngle)
		{
			return;
		}
		State.AppliedAngle = Angle;
		const bool bRest = Angle == 0.0f;
		const FQuat Turn(State.UpAxis, FMath::DegreesToRadians(Angle));
		auto Place = [&State, &Turn, bRest](USceneComponent* Component, const FVector& Location, const FQuat& Rotation)
		{
			if (!Component)
			{
				return;
			}
			if (bRest)
			{
				Component->SetRelativeLocationAndRotation(Location, Rotation);
				return;
			}
			Component->SetRelativeLocationAndRotation(State.SheetCentre + Turn.RotateVector(Location - State.SheetCentre), Turn * Rotation);
		};
		Place(Actor.PhotoMesh, State.PhotoBaseLocation, State.PhotoBaseRotation);
		Place(Actor.PrintEdgeMesh, State.SheetCentre, State.SheetRotation);
		Place(Actor.PrintBackMesh, State.BackLocation, State.BackRotation);
		Place(Actor.PrintBackDateText, State.TextLocation, State.TextRotation);
	}

	static void LayoutPaper(AMemoryPhotoActor& Actor, bool bForce)
	{
		FMemoryPhotoPrintMotionState* StatePtr = Actor.PrintMotion.Get();
		if (!StatePtr || !StatePtr->bPaperReady || !Actor.PhotoMesh)
		{
			return;
		}
		FMemoryPhotoPrintMotionState& State = *StatePtr;

		const float PhotoWidth = Actor.GetDisplayWidth();
		const float PhotoHeight = Actor.GetDisplayHeight();
		const float Border = Actor.PrintBorderOverrideCm >= 0.0f ? Actor.PrintBorderOverrideCm : FMath::Max(Actor.PrintBorderCm, 0.0f);
		const float Bottom = Actor.PrintBorderBottomOverrideCm >= 0.0f ? Actor.PrintBorderBottomOverrideCm : FMath::Max(Actor.PrintBorderBottomCm, 0.0f);
		const float Thickness = FMath::Max(Actor.PrintThicknessCm, 0.01f);
		// Paper sizes are real centimetres at the layout's scale, so they stay put under hover and expand.
		const FVector ScaleSource = Actor.bHasStoredOriginalTransform ? Actor.LayoutTransform.GetScale3D() : Actor.GetActorScale3D();
		const float Scale = FMath::Max(ScaleSource.GetAbsMax(), 0.01f);

		// Photo axes from its mesh: X is the width, Y the height and Z the front normal. Image-up is
		// whichever way along Y points up in the world (photos display upright today). Decided once,
		// from the first clearly upright pose, so a tilted layout later cannot turn the border over.
		const FQuat PhotoRotation = State.PhotoBaseRotation;
		const FVector MeshY = PhotoRotation.RotateVector(FVector::YAxisVector);
		bool bJustResolvedUp = false;
		if (!State.bUpResolved)
		{
			const FQuat ActorRotation = Actor.bHasStoredOriginalTransform ? Actor.LayoutTransform.GetRotation() : Actor.GetActorQuat();
			const float WorldUp = static_cast<float>(ActorRotation.RotateVector(MeshY).Z);
			if (FMath::Abs(WorldUp) > 0.3f)
			{
				State.UpSign = WorldUp < 0.0f ? -1.0f : 1.0f;
				State.bUpResolved = true;
				bJustResolvedUp = true;
			}
		}

		const bool bSame = State.bHasLayout && !bJustResolvedUp
			&& PhotoWidth == State.KeyPhotoWidth && PhotoHeight == State.KeyPhotoHeight
			&& Border == State.KeyBorder && Bottom == State.KeyBottom
			&& Thickness == State.KeyThickness && Scale == State.KeyScale;
		if (!bForce && bSame)
		{
			return;
		}
		if (!bForce && State.bHasLayout && State.bBackShowing)
		{
			// Resizing a card whose back faces the viewer would pop: wait for the edge-on moment.
			State.bLayoutPending = true;
			return;
		}
		State.bLayoutPending = false;
		State.bHasLayout = true;
		State.KeyPhotoWidth = PhotoWidth;
		State.KeyPhotoHeight = PhotoHeight;
		State.KeyBorder = Border;
		State.KeyBottom = Bottom;
		State.KeyThickness = Thickness;
		State.KeyScale = Scale;

		State.WidthAxis = PhotoRotation.RotateVector(FVector::XAxisVector);
		State.UpAxis = MeshY * State.UpSign;
		// The picture is seen from the actor's +X side (the layout turns +X toward the player), which
		// is not always the plane mesh's +Z: the Meadow photo's plane faces away and its two-sided
		// material is read from behind. The print's front is whichever way along the mesh normal
		// points to +X, and paper, back and date go on the other side.
		const FVector MeshNormal = PhotoRotation.RotateVector(FVector::ZAxisVector);
		const bool bMeshFacesFront = MeshNormal.X >= 0.0f;
		State.NormalAxis = bMeshFacesFront ? MeshNormal : -MeshNormal;

		FVector BoundsMin = FVector::ZeroVector;
		FVector BoundsMax = FVector::ZeroVector;
		Actor.PhotoMesh->GetLocalBounds(BoundsMin, BoundsMax);
		const FVector PhotoCentre = State.PhotoBaseLocation
			+ PhotoRotation.RotateVector((BoundsMin + BoundsMax) * 0.5f * Actor.PhotoMesh->GetRelativeScale3D());

		const float LocalPerCm = 1.0f / Scale;
		const float BorderLocal = Border * LocalPerCm;
		const float BottomLocal = Bottom * LocalPerCm;
		State.LocalPerWorldCm = LocalPerCm;
		State.ThicknessLocal = Thickness * LocalPerCm;
		State.ProudLocal = MRPhotoPrint_ProudCm * LocalPerCm;
		State.SheetWidth = PhotoWidth + 2.0f * BorderLocal;
		State.SheetHeight = PhotoHeight + BorderLocal + BottomLocal;

		const FVector Up = State.UpAxis;
		const FVector Normal = State.NormalAxis;
		State.SheetCentre = PhotoCentre + Up * ((BorderLocal - BottomLocal) * 0.5f) - Normal * (State.ProudLocal + State.ThicknessLocal * 0.5f);
		State.SheetRotation = PhotoRotation;
		State.TopEdgeCentre = State.SheetCentre + Up * (State.SheetHeight * 0.5f);
		State.BackLocation = State.SheetCentre - Normal * (State.ThicknessLocal * 0.5f + State.ProudLocal);
		// The engine plane faces its +Z; the back must face -Normal. When the mesh already faces away
		// from the front, its own rotation does; otherwise half a turn about its Y.
		State.BackRotation = bMeshFacesFront ? PhotoRotation * FQuat(FVector::YAxisVector, PI) : PhotoRotation;
		State.TextLocation = State.SheetCentre - Normal * (State.ThicknessLocal * 0.5f + 2.0f * State.ProudLocal)
			- Up * (State.SheetHeight * 0.5f - BottomLocal * 0.5f);
		// Text reads from its +X side: face away from the photo, upright along image-up.
		State.TextRotation = FRotationMatrix::MakeFromXZ(-Normal, Up).ToQuat();
		State.bDateFits = Bottom >= MRPhotoPrint_DateMinBorderCm;

		// Engine cube and plane are 100 cm across.
		if (Actor.PrintEdgeMesh)
		{
			Actor.PrintEdgeMesh->SetRelativeScale3D(FVector(State.SheetWidth, State.SheetHeight, State.ThicknessLocal) / 100.0f);
		}
		if (Actor.PrintBackMesh)
		{
			Actor.PrintBackMesh->SetRelativeScale3D(FVector(State.SheetWidth / 100.0f, State.SheetHeight / 100.0f, 1.0f));
		}
		if (Actor.PrintBackDateText)
		{
			Actor.PrintBackDateText->SetWorldSize(FMath::Min(MRPhotoPrint_DateWorldCm, Bottom * 0.6f) * LocalPerCm);
		}

		ApplyFlipAngle(Actor, State, State.DisplayAngle, true);
		FitHoverFrame(Actor);
		State.Settle.Config.RotationAxisLocal = State.WidthAxis;
		State.Follower.Config.FrontAxisLocal = State.NormalAxis;
		State.Follower.Config.UpAxisLocal = State.UpAxis;
	}

	// The hover halo (child of PhotoMesh) moves behind the sheet and grows to the sheet's size, so it
	// rims the paper instead of hiding behind it.
	static void FitHoverFrame(AMemoryPhotoActor& Actor)
	{
		FMemoryPhotoPrintMotionState* State = Actor.PrintMotion.Get();
		if (!State || !State->bHasLayout || !Actor.HoverFrameMesh || !Actor.PhotoMesh)
		{
			return;
		}
		const FVector PhotoScale = Actor.PhotoMesh->GetRelativeScale3D();
		if (FMath::Abs(PhotoScale.X) < KINDA_SMALL_NUMBER || FMath::Abs(PhotoScale.Y) < KINDA_SMALL_NUMBER || FMath::Abs(PhotoScale.Z) < KINDA_SMALL_NUMBER)
		{
			return;
		}
		const FVector Behind = State->SheetCentre - State->NormalAxis * (State->ThicknessLocal * 0.5f + 3.0f * State->ProudLocal);
		const FVector Relative = State->PhotoBaseRotation.UnrotateVector(Behind - State->PhotoBaseLocation) / PhotoScale;
		Actor.HoverFrameMesh->SetRelativeLocation(Relative);
		Actor.HoverFrameMesh->SetRelativeScale3D(FVector(
			State->SheetWidth * Actor.HoverFrameScale.X / (100.0f * PhotoScale.X),
			State->SheetHeight * Actor.HoverFrameScale.Y / (100.0f * PhotoScale.Y),
			Actor.HoverFrameScale.Z));
	}

	static void UpdateBackText(AMemoryPhotoActor& Actor)
	{
		FMemoryPhotoPrintMotionState* State = Actor.PrintMotion.Get();
		if (!State || !Actor.PrintBackDateText)
		{
			return;
		}
		const bool bVisible = MRPhotoPrint_IsEnabled()
			&& State->bDateFits
			&& !Actor.PhotoDate.IsEmpty()
			&& !State->bPaperHiddenByOpacity
			&& (State->bBackShowing || State->Flip.IsFlipping() || Actor.PrintState == EMemoryRoomPrintState::Held);
		if (bVisible)
		{
			Actor.PrintBackDateText->SetText(Actor.PhotoDate);
		}
		if (Actor.PrintBackDateText->IsVisible() != bVisible)
		{
			Actor.PrintBackDateText->SetVisibility(bVisible);
		}
	}

	static void OnOpacity(AMemoryPhotoActor& Actor, float Opacity)
	{
		FMemoryPhotoPrintMotionState* State = Actor.PrintMotion.Get();
		if (!State || !State->bPaperReady)
		{
			return;
		}
		const bool bHide = Opacity < MRPhotoPrint_PaperMinOpacity;
		if (bHide == State->bPaperHiddenByOpacity)
		{
			return;
		}
		State->bPaperHiddenByOpacity = bHide;
		if (Actor.PrintEdgeMesh)
		{
			Actor.PrintEdgeMesh->SetVisibility(!bHide);
		}
		if (Actor.PrintBackMesh)
		{
			Actor.PrintBackMesh->SetVisibility(!bHide);
		}
		UpdateBackText(Actor);
	}

	// While the back faces the viewer the picture is not drawn, so it can never show around or
	// through the paper. Called only where the faces swap (edge-on, or a snap), so nothing pops.
	// Visual only: PhotoMesh keeps its collision, so hover and laser hits still land.
	static void MRRevealFix_SyncPhotoMesh(AMemoryPhotoActor& Actor, const FMemoryPhotoPrintMotionState& State)
	{
		if (!Actor.PhotoMesh)
		{
			return;
		}
		const bool bDraw = !State.bBackShowing;
		if (Actor.PhotoMesh->GetVisibleFlag() != bDraw)
		{
			// Not propagated: the hover halo under PhotoMesh keeps its own visibility.
			Actor.PhotoMesh->SetVisibility(bDraw, false);
		}
	}

	static FTransform HomeTarget(const AMemoryPhotoActor& Actor, const FMemoryPhotoPrintMotionState& State)
	{
		return State.bHomeSet ? Actor.PrintHome.HomeWorld : Actor.LayoutTransform;
	}

	// True while the print drives the actor transform itself (held, flying, settling, placed...).
	static bool OwnsTransform(const AMemoryPhotoActor& Actor)
	{
		const FMemoryPhotoPrintMotionState* State = Active(Actor);
		return State && (Actor.PrintState != EMemoryRoomPrintState::Home
			|| State->Flight.IsActive() || State->Settle.IsActive() || State->GraceRemaining > 0.0f);
	}

	static bool BlocksIdleDrift(const AMemoryPhotoActor& Actor)
	{
		return Active(Actor) && (Actor.bPrintHanging || OwnsTransform(Actor));
	}

	static bool WantsTick(const AMemoryPhotoActor& Actor)
	{
		const FMemoryPhotoPrintMotionState* State = Active(Actor);
		return State && (State->Flip.IsFlipping()
			|| State->GraceRemaining > 0.0f
			|| State->Flight.IsActive()
			|| State->Settle.IsActive()
			|| State->PendingAutoFlipAt >= 0.0
			|| (Actor.bPrintHanging && State->bHangAwake && !Actor.IsHidden()));
	}

	static bool HangPoseIsZero(const FMemoryPhotoPrintMotionState& State)
	{
		return State.HangPose.PitchDegrees == 0.0f && State.HangPose.YawDegrees == 0.0f;
	}

	// Base with the hang pose applied about the top edge (pitch about the width, yaw about up).
	static FTransform HangTransform(const FMemoryPhotoPrintMotionState& State, const FTransform& Base)
	{
		if (HangPoseIsZero(State))
		{
			return Base;
		}
		const FQuat Swing = FQuat(State.WidthAxis, FMath::DegreesToRadians(State.HangPose.PitchDegrees))
			* FQuat(State.UpAxis, FMath::DegreesToRadians(State.HangPose.YawDegrees));
		const FTransform AboutPivot = FTransform(-State.TopEdgeCentre) * FTransform(Swing) * FTransform(State.TopEdgeCentre);
		return AboutPivot * Base;
	}

	// Called from SetLayoutTransform after the new layout is stored. True = the print owns the
	// transform right now, so the caller must not move the actor.
	static bool OnLayoutTransform(AMemoryPhotoActor& Actor)
	{
		FMemoryPhotoPrintMotionState* State = Active(Actor);
		if (!State)
		{
			return false;
		}
		LayoutPaper(Actor, false);
		if (!OwnsTransform(Actor))
		{
			return false;
		}
		if (!State->bHomeSet)
		{
			if (State->Flight.IsActive())
			{
				State->Flight.SetHome(Actor.LayoutTransform);
			}
			else if (State->Settle.IsActive() && Actor.PrintState == EMemoryRoomPrintState::Home)
			{
				State->Settle.SetTarget(Actor.LayoutTransform);
			}
		}
		return true;
	}

	// After the actor snapped to its layout: keep a hanging print's current swing.
	static void ApplyRestPose(AMemoryPhotoActor& Actor)
	{
		const FMemoryPhotoPrintMotionState* State = Active(Actor);
		if (State && Actor.bPrintHanging && !HangPoseIsZero(*State))
		{
			Actor.SetActorTransform(HangTransform(*State, Actor.LayoutTransform), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	static void ScheduleGust(AMemoryPhotoActor& Actor, double FromTime)
	{
		FMemoryPhotoPrintMotionState* State = Active(Actor);
		UWorld* World = Actor.GetWorld();
		if (!State || !World)
		{
			return;
		}
		World->GetTimerManager().ClearTimer(State->GustTimer);
		if (!Actor.bPrintHanging || Actor.PrintSwayScale <= 0.0f)
		{
			return;
		}
		// Once per gust: walk forward to the next time a gust passes this print.
		const double Now = World->GetTimeSeconds();
		double WakeAt = FromTime + MRPhotoPrint_GustSearchSeconds;
		for (float Ahead = MRPhotoPrint_GustSearchStepSeconds; Ahead <= MRPhotoPrint_GustSearchSeconds; Ahead += MRPhotoPrint_GustSearchStepSeconds)
		{
			if (FMRPrintHangSway::GustGainAt(FromTime + Ahead, State->AlongLineCm, 0, State->Sway.Config) > MRPhotoPrint_GustAwakeGain)
			{
				WakeAt = FromTime + Ahead;
				break;
			}
		}
		TWeakObjectPtr<AMemoryPhotoActor> WeakActor(&Actor);
		World->GetTimerManager().SetTimer(State->GustTimer, FTimerDelegate::CreateWeakLambda(&Actor, [WeakActor]()
		{
			if (AMemoryPhotoActor* Photo = WeakActor.Get())
			{
				FMemoryPhotoPrintMotionState::WakeForGust(*Photo);
			}
		}), static_cast<float>(FMath::Max(WakeAt - Now, 0.01)), false);
	}

	static void WakeForGust(AMemoryPhotoActor& Actor)
	{
		FMemoryPhotoPrintMotionState* State = Active(Actor);
		if (!State || !Actor.bPrintHanging)
		{
			return;
		}
		const double Now = GetNow(Actor);
		FVector Camera;
		const bool bNear = !GetCameraLocation(Actor, Camera)
			|| FVector::DistSquared(Camera, Actor.GetActorLocation()) <= FMath::Square(MRPhotoPrint_SwayWakeDistanceCm);
		if (Actor.IsHidden() || !bNear)
		{
			// Hidden or far: skip this gust, look for the next.
			ScheduleGust(Actor, Now + State->Sway.Config.GustSeconds);
			return;
		}
		State->bHangAwake = true;
		Actor.UpdateTickEnabled();
	}

	static void StepHang(AMemoryPhotoActor& Actor, FMemoryPhotoPrintMotionState& State, float Dt, double Now)
	{
		// Wind only during a gust, rising and falling with it, so a print between gusts rests still.
		const float Gain = FMRPrintHangSway::GustGainAt(Now, State.AlongLineCm, 0, State.Sway.Config);
		State.Sway.SetWindScale(Actor.PrintSwayScale * (Gain - 1.0f) / FMath::Max(Gain, 1.0f));
		State.HangPose = State.Sway.Step(Dt, Now, State.AlongLineCm);

		const bool bSwinging = Now < State.SwingQuietAt;
		const bool bGust = Gain > MRPhotoPrint_GustAwakeGain;
		if (!bSwinging && !bGust)
		{
			State.bHangAwake = false;
			State.HangPose = FMRPrintHangPose();
			State.Sway.ResetSwing();
			ScheduleGust(Actor, Now);
		}

		if (!Actor.bExpanded && !Actor.bHovered && !Actor.bAnimating && !Actor.bHoverFollowing)
		{
			Actor.SetActorTransform(HangTransform(State, Actor.LayoutTransform), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	static void FinishReturn(AMemoryPhotoActor& Actor, FMemoryPhotoPrintMotionState& State)
	{
		const FTransform Home = HomeTarget(Actor, State);
		Actor.PrintState = EMemoryRoomPrintState::Home;
		Actor.SetActorTransform(Home, false, nullptr, ETeleportType::TeleportPhysics);
		Actor.TargetTransform = Actor.LayoutTransform;
		Actor.AnimationStartTransform = Actor.LayoutTransform;
		Actor.bAnimating = false;
		Actor.bHoverFollowing = false;
		PlayFeedback(Actor, EMemoryRoomFeedback::PhotoReturn);

		if (Actor.bPrintHanging && Actor.PrintSwayScale > 0.0f)
		{
			// Lands on the line with a swing that settles over about 2 s.
			State.Sway.ResetSwing();
			State.Sway.AddSwing(State.Sway.Config.ReturnSwingDegrees);
			State.SwingQuietAt = GetNow(Actor) + State.Sway.Config.ImpulseSettleSeconds * MRPhotoPrint_SwingAwakeFactor;
			State.bHangAwake = true;
		}
		else
		{
			State.Settle.Start(Home, Home);
		}
		UpdateBackText(Actor);
	}

	static void Tick(AMemoryPhotoActor& Actor, float Dt)
	{
		FMemoryPhotoPrintMotionState* StatePtr = Active(Actor);
		if (!StatePtr)
		{
			return;
		}
		FMemoryPhotoPrintMotionState& State = *StatePtr;
		const double Time = GetNow(Actor);

		if (State.PendingAutoFlipAt >= 0.0 && Time >= State.PendingAutoFlipAt && !State.Flip.IsFlipping())
		{
			State.PendingAutoFlipAt = -1.0;
			if (State.bBackShowing)
			{
				Actor.SetPrintFace(EMemoryRoomPrintFace::Front, true);
			}
		}

		if (State.Flip.IsFlipping())
		{
			const FMRPrintFlipStep Step = State.Flip.Step(Dt);
			State.DisplayAngle = Step.AngleDegrees;
			bool bPlaced = false;
			if (Step.bSwapNow)
			{
				// Edge-on: the faces swap here, and a size change that waited behind the back lands now.
				State.bBackShowing = !Step.bFrontVisible;
				MRRevealFix_SyncPhotoMesh(Actor, State);
				if (State.bLayoutPending)
				{
					LayoutPaper(Actor, true);
					bPlaced = true;
				}
				if (Step.bFrontVisible)
				{
					PlayFeedback(Actor, EMemoryRoomFeedback::PrintFlip);
				}
			}
			if (!bPlaced)
			{
				ApplyFlipAngle(Actor, State, Step.AngleDegrees, false);
			}
			if (Step.bFinished)
			{
				const bool bUp = State.Flip.IsTargetFaceUp();
				Actor.PrintFace = bUp ? EMemoryRoomPrintFace::Front : EMemoryRoomPrintFace::Back;
				State.bBackShowing = !bUp;
				MRRevealFix_SyncPhotoMesh(Actor, State);
				if (bUp && State.bLayoutPending)
				{
					LayoutPaper(Actor, true);
				}
			}
			UpdateBackText(Actor);
		}

		if (State.GraceRemaining > 0.0f)
		{
			State.GraceRemaining -= Dt;
			if (State.GraceRemaining <= 0.0f)
			{
				State.GraceRemaining = 0.0f;
				Actor.StartReturnHome();
			}
		}

		if (State.Flight.IsActive())
		{
			const FMRPrintMotionStep Step = State.Flight.Step(Dt);
			Actor.SetActorTransform(Step.Transform, false, nullptr, ETeleportType::TeleportPhysics);
			if (Step.bFinished)
			{
				FinishReturn(Actor, State);
			}
		}
		else if (State.Settle.IsActive())
		{
			const FMRPrintMotionStep Step = State.Settle.Step(Dt);
			Actor.SetActorTransform(Step.Transform, false, nullptr, ETeleportType::TeleportPhysics);
			if (Step.bContactNow)
			{
				PlayFeedback(Actor, EMemoryRoomFeedback::PhotoSettle);
			}
		}
		else if (Actor.bPrintHanging && State.bHangAwake && Actor.PrintState == EMemoryRoomPrintState::Home)
		{
			StepHang(Actor, State, Dt, Time);
		}
	}

	static void OnTextureApplied(AMemoryPhotoActor& Actor)
	{
		FMemoryPhotoPrintMotionState* State = Active(Actor);
		if (!State)
		{
			return;
		}
		const bool bHeadingDown = State->Flip.IsFlipping() ? !State->Flip.IsTargetFaceUp() : State->bBackShowing;
		if (!bHeadingDown)
		{
			return;
		}
		// Take the next free flip slot, at least 120 ms after the last one anywhere.
		const double Time = GetNow(Actor);
		const UWorld* FlipWorld = Actor.GetWorld();
		if (MRPhotoPrint_LastAutoFlipTime > Time + 60.0 || MRPhotoPrint_LastAutoFlipTime < 0.0
			|| MRRevealFix_AutoFlipWorld.Get() != FlipWorld)
		{
			MRRevealFix_AutoFlipWorld = FlipWorld;
			MRPhotoPrint_LastAutoFlipTime = Time - MRPhotoPrint_AutoFlipSpacingSeconds; // new world or first flip
		}
		const double Slot = FMath::Max(Time, MRPhotoPrint_LastAutoFlipTime + MRPhotoPrint_AutoFlipSpacingSeconds);
		MRPhotoPrint_LastAutoFlipTime = Slot;
		State->PendingAutoFlipAt = Slot;
		Actor.UpdateTickEnabled();
	}

	// The print's grip point on the paper and the actor transform that puts it at GripWorld.
	static FTransform MakeHeldTarget(const AMemoryPhotoActor& Actor, const FMemoryPhotoPrintMotionState& State, const FTransform& GripWorld)
	{
		const FQuat GripRotation = GripWorld.GetRotation().GetNormalized();
		// The print stands on the hand facing back along the grip's -X (toward the user), upright along its Z.
		const FQuat Desired = FRotationMatrix::MakeFromXZ(-GripRotation.GetForwardVector(), GripRotation.GetUpVector()).ToQuat()
			* FRotationMatrix::MakeFromXZ(State.NormalAxis, State.UpAxis).ToQuat().Inverse();

		const FVector ViewerRight = FVector::CrossProduct(State.UpAxis, -State.NormalAxis).GetSafeNormal();
		const float ThumbSide = Actor.PrintHeldHand == EMemoryRoomHand::Right ? 1.0f : -1.0f;
		const FVector GripLocal = State.SheetCentre
			- State.UpAxis * (State.SheetHeight * 0.5f - MRPhotoPrint_GripInsetCm * State.LocalPerWorldCm)
			+ ViewerRight * (ThumbSide * MRPhotoPrint_GripThumbFraction * State.SheetWidth);

		const FVector Scale = State.HeldScale;
		return FTransform(Desired, GripWorld.GetLocation() - Desired.RotateVector(GripLocal * Scale), Scale);
	}

	static void StopMotion(AMemoryPhotoActor& Actor, FMemoryPhotoPrintMotionState& State)
	{
		State.GraceRemaining = 0.0f;
		State.Settle = FMRPrintSettle();
		State.Flight = FMRPrintReturnFlight();
		ApplyConfigs(Actor, State);
	}

	static void SetFlexAmount(AMemoryPhotoActor& Actor, FMemoryPhotoPrintMotionState& State, float Amount)
	{
		if (!Actor.DynamicMaterial)
		{
			return;
		}
		if (State.FlexParamState < 0)
		{
			State.FlexParamState = Actor.MaterialHasScalarParameter(TEXT("FlexAmount")) ? 1 : 0;
		}
		if (State.FlexParamState == 1)
		{
			Actor.DynamicMaterial->SetScalarParameterValue(TEXT("FlexAmount"), Amount);
		}
	}
};

AMemoryPhotoActor::AMemoryPhotoActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	PhotoMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PhotoMesh"));
	PhotoMesh->SetupAttachment(SceneRoot);
	PhotoMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	PhotoMesh->SetCollisionObjectType(ECC_WorldDynamic);
	PhotoMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	PhotoMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	// The photo drops a soft shadow so it reads as hanging in the space, not pasted onto it.
	// Only photos inside the sun's short shadow distance actually cast (see the sky dome).
	PhotoMesh->SetCastShadow(bPhotoCastsShadow);
	PhotoMesh->bCastFarShadow = false;
	PhotoMesh->bCastDynamicShadow = bPhotoCastsShadow;

	HoverFrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HoverFrame"));
	HoverFrameMesh->SetupAttachment(PhotoMesh);
	HoverFrameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HoverFrameMesh->SetGenerateOverlapEvents(false);
	HoverFrameMesh->SetHiddenInGame(true);
	HoverFrameMesh->SetCastShadow(false);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(SceneRoot);
	// Local Z is the photo's normal, so sit the light just off the front face; inside the
	// plane it would light almost nothing.
	GlowLight->SetRelativeLocation(FVector(0.0f, 0.0f, 18.0f));
	GlowLight->SetMobility(EComponentMobility::Movable);
	// Shadow casting from a dozen lights is not affordable on a Quest, and the room has
	// little for them to fall on anyway.
	GlowLight->SetCastShadows(false);
	GlowLight->bAffectsWorld = true;
	GlowLight->SetIntensityUnits(ELightUnits::Unitless);
	GlowLight->SetAttenuationRadius(320.0f);
	GlowLight->SetIntensity(0.0f);
	GlowLight->SetVisibility(false);

	MetadataRoot = CreateDefaultSubobject<USceneComponent>(TEXT("MetadataRoot"));
	MetadataRoot->SetupAttachment(SceneRoot);

	MetadataPanelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MetadataPanel"));
	MetadataPanelMesh->SetupAttachment(MetadataRoot);
	MetadataPanelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MetadataPanelMesh->SetGenerateOverlapEvents(false);
	MetadataPanelMesh->SetCastShadow(false);

	TitleText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MetadataTitle"));
	TitleText->SetupAttachment(MetadataRoot);
	DateText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MetadataDate"));
	DateText->SetupAttachment(MetadataRoot);
	LocationText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MetadataLocation"));
	LocationText->SetupAttachment(MetadataRoot);
	CaptionText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MetadataCaption"));
	CaptionText->SetupAttachment(MetadataRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PanelMeshFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PanelMeshFinder.Succeeded())
	{
		MetadataPanelMesh->SetStaticMesh(PanelMeshFinder.Object);
		HoverFrameMesh->SetStaticMesh(PanelMeshFinder.Object);
	}

	// Deliberately left unset. It used to default to M_ValidTargetBeam, which is the
	// pointer's beam material - once that is made bright and additive, sharing it turns the
	// hover frame into a photo-sized glowing rectangle. Assign a dim material in the
	// Blueprint if you want a hover halo; otherwise the frame just stays hidden.
	HoverFrameMaterial = nullptr;

	MoveSpeed = 6.0f;
	RotationSpeed = 6.0f;
	ScaleSpeed = 6.0f;
	PositionTolerance = 0.5f;
	RotationTolerance = 0.5f;
	ScaleTolerance = 0.005f;
	AnimationDuration = 0.22f;
	ExpandedScale = 2.0f;
	HoverAmountParameterName = TEXT("HoverAmount");
	EmissiveStrengthParameterName = TEXT("EmissiveStrength");
	HoverAmount = 1.0f;
	// Kept subtle: the pointer spark already confirms the target, so the photo only needs
	// a faint lift in brightness, not a full glow.
	HoverEmissiveStrength = 0.12f;
	BasePhotoHeight = 1.0f;
	MinPhotoWidth = 0.25f;
	MaxPhotoWidth = 4.0f;
	PhotoTextureParameterName = TEXT("PhotoTexture");
	LoadedImageWidth = 0;
	LoadedImageHeight = 0;
	LoadedAspectRatio = 0.0f;
	PhotoOrientation = EMemoryPhotoOrientation::Square;
	LoadedFilePath = TEXT("");
	SquareAspectTolerance = 0.05f;
	LandscapeDisplayHeight = BasePhotoHeight * 100.0f;
	PortraitDisplayHeight = BasePhotoHeight * 100.0f;
	SquareDisplaySize = BasePhotoHeight * 100.0f;
	MinimumDisplayWidth = MinPhotoWidth * 100.0f;
	MaximumDisplayWidth = MaxPhotoWidth * 100.0f;
	MaximumDisplayHeight = MaxPhotoWidth * 100.0f;
	HoverScaleMultiplier = 1.01f;
	HoverOffset = 1.25f;
	HoverFrameScale = FVector(1.045f, 1.045f, 1.0f);
	HoverFrameDepthOffset = -0.15f;
	bEnableHoverScale = true;
	bEnableHoverOffset = true;
	bEnableHoverOutline = false;
	HoverCustomDepthStencilValue = 1;
	bEnableHoverLayoutDebugLogging = false;
	PhotoTitle = FText::FromString(TEXT("Untitled Memory"));
	PhotoDate = FText::GetEmpty();
	PhotoLocation = FText::GetEmpty();
	PhotoCaption = FText::GetEmpty();
	MetadataRelativeLocation = FVector(0.0f, 0.0f, -70.0f);
	MetadataPanelScale = FVector(0.9f, 0.28f, 1.0f);
	MetadataPanelOpacityParameterName = TEXT("Opacity");
	MetadataFadeDuration = 0.18f;
	MetadataTextColor = FColor::White;

	MetadataRoot->SetRelativeLocation(MetadataRelativeLocation);
	MetadataPanelMesh->SetRelativeScale3D(MetadataPanelScale);
	HoverFrameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, HoverFrameDepthOffset));
	HoverFrameMesh->SetRelativeScale3D(HoverFrameScale);
	if (HoverFrameMaterial)
	{
		HoverFrameMesh->SetMaterial(0, HoverFrameMaterial);
	}

	UTextRenderComponent* TextComponents[] = { TitleText, DateText, LocationText, CaptionText };
	const FVector TextLocations[] = { FVector(0.0f, -28.0f, 2.0f), FVector(0.0f, -10.0f, 2.0f), FVector(0.0f, 8.0f, 2.0f), FVector(0.0f, 28.0f, 2.0f) };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (TextComponents[Index])
		{
			TextComponents[Index]->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
			TextComponents[Index]->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
			TextComponents[Index]->SetWorldSize(Index == 0 ? 9.0f : 6.0f);
			TextComponents[Index]->SetRelativeLocation(TextLocations[Index]);
			TextComponents[Index]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	MetadataAlpha = 0.0f;
	MetadataFadeElapsed = 0.0f;
	MetadataFadeStartAlpha = 0.0f;
	MetadataFadeTargetAlpha = 0.0f;
	LastLayoutScrollOffset = 0.0f;
	PhotoMeshAspectScale = FVector::OneVector;
	BaseVisualScale = FVector::OneVector;
	DisplayWidth = SquareDisplaySize;
	DisplayHeight = SquareDisplaySize;
	AssignedPhotoIndex = INDEX_NONE;
	AssignmentGeneration = 0;
	AssignedStableMediaId = TEXT("");
	AssignedContentUri = TEXT("");
	bHasStoredOriginalTransform = false;
	bHasHoverSourceLocation = false;
	bHovered = false;
	bExpanded = false;
	AnimationElapsed = 0.0f;
	bAnimating = false;
	bHoverFollowing = false;
	bMetadataFading = false;
	bPendingMetadataFadeIn = false;
	bPendingCollapse = false;
	bUseMaterialHover = false;
}

void AMemoryPhotoActor::BeginPlay()
{
	Super::BeginPlay();

	if (PhotoMesh && PhotoMesh->GetMaterial(0))
	{
		DynamicMaterial = PhotoMesh->CreateDynamicMaterialInstance(0);
		LastAppliedMaterialOpacity = -1.0f;
		LastAppliedMaterialBlurAmount = -1.0f;
		LastAppliedMaterialBrightness = -1.0f;
		bUseMaterialHover = MaterialHasScalarParameter(HoverAmountParameterName) || MaterialHasScalarParameter(EmissiveStrengthParameterName);
		ApplyFrameStyleToMaterial();
	}

	UpdatePhotoMeshAspectRatio();

	if (MetadataPanelMaterial && MetadataPanelMesh)
	{
		MetadataPanelMesh->SetMaterial(0, MetadataPanelMaterial);
	}
	// The theme's glass slab is already a dynamic instance shared by every photo; a dynamic
	// instance cannot parent another one, and the slab has no opacity parameter anyway.
	if (MetadataPanelMesh && MetadataPanelMesh->GetMaterial(0) && !MetadataPanelMesh->GetMaterial(0)->IsA<UMaterialInstanceDynamic>())
	{
		DynamicMetadataPanelMaterial = MetadataPanelMesh->CreateDynamicMaterialInstance(0);
	}

	MetadataRoot->SetRelativeLocation(MetadataRelativeLocation);
	MetadataPanelMesh->SetRelativeScale3D(MetadataPanelScale);
	if (HoverFrameMesh)
	{
		HoverFrameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, HoverFrameDepthOffset));
		HoverFrameMesh->SetRelativeScale3D(HoverFrameScale);
		if (HoverFrameMaterial)
		{
			HoverFrameMesh->SetMaterial(0, HoverFrameMaterial);
		}
	}
	UpdateHoverFeedback();
	UpdateMetadataText();
	SetMetadataAlpha(0.0f);

	FMemoryPhotoPrintMotionState::BeginPlay(*this);
}

void AMemoryPhotoActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bThrowFlying)
	{
		StepThrowFlight(DeltaTime);
	}

	if (bAnimating)
	{
		AnimationElapsed += FMath::Max(DeltaTime, 0.0f);
		const float Duration = FMath::Max(AnimationDuration, KINDA_SMALL_NUMBER);
		const float Alpha = FMath::Clamp(AnimationElapsed / Duration, 0.0f, 1.0f);
		const float SmoothAlpha = Alpha * Alpha * (3.0f - 2.0f * Alpha);

		FTransform NewTransform;
		NewTransform.Blend(AnimationStartTransform, TargetTransform, SmoothAlpha);
		SetActorTransform(NewTransform, false, nullptr, ETeleportType::TeleportPhysics);

		if (Alpha >= 1.0f)
		{
			SetActorTransform(TargetTransform, false, nullptr, ETeleportType::TeleportPhysics);
			bAnimating = false;
			if (bPendingCollapse)
			{
				bPendingCollapse = false;
				bExpanded = false;
			}
			if (bPendingMetadataFadeIn)
			{
				bPendingMetadataFadeIn = false;
				StartMetadataFade(true);
			}
		}
	}
	else if (bHoverFollowing && bHovered && !bExpanded)
	{
		const FTransform CurrentTransform = GetActorTransform();
		const FVector NewLocation = FMath::VInterpTo(CurrentTransform.GetLocation(), TargetTransform.GetLocation(), DeltaTime, MoveSpeed);
		const FQuat NewRotation = FMath::QInterpTo(CurrentTransform.GetRotation(), TargetTransform.GetRotation(), DeltaTime, RotationSpeed);
		const FVector NewScale = FMath::VInterpTo(CurrentTransform.GetScale3D(), TargetTransform.GetScale3D(), DeltaTime, ScaleSpeed);
		SetActorTransform(FTransform(NewRotation, NewLocation, NewScale), false, nullptr, ETeleportType::TeleportPhysics);
		const bool bAlreadyAtTarget = FVector::DistSquared(NewLocation, TargetTransform.GetLocation()) <= FMath::Square(PositionTolerance)
			&& NewRotation.AngularDistance(TargetTransform.GetRotation()) <= FMath::DegreesToRadians(RotationTolerance)
			&& FVector::DistSquared(NewScale, TargetTransform.GetScale3D()) <= FMath::Square(ScaleTolerance);
		bHoverFollowing = !bAlreadyAtTarget;
	}

	if (bMetadataFading)
	{
		MetadataFadeElapsed += FMath::Max(DeltaTime, 0.0f);
		const float Duration = FMath::Max(MetadataFadeDuration, KINDA_SMALL_NUMBER);
		const float Alpha = FMath::Clamp(MetadataFadeElapsed / Duration, 0.0f, 1.0f);
		const float SmoothAlpha = Alpha * Alpha * (3.0f - 2.0f * Alpha);
		SetMetadataAlpha(FMath::Lerp(MetadataFadeStartAlpha, MetadataFadeTargetAlpha, SmoothAlpha));
		if (Alpha >= 1.0f)
		{
			bMetadataFading = false;
			SetMetadataAlpha(MetadataFadeTargetAlpha);
		}
	}

	if (ShouldIdleDrift())
	{
		ApplyIdleDrift();
	}

	FMemoryPhotoPrintMotionState::Tick(*this, DeltaTime);

	UpdateTickEnabled();
}

bool AMemoryPhotoActor::LoadImageFromFile(const FString& FilePath, int32 MaximumRuntimeTextureDimension)
{
	FString NormalizedFilePath = FilePath;
	NormalizedFilePath.TrimStartAndEndInline();
	FPaths::NormalizeFilename(NormalizedFilePath);

	if (NormalizedFilePath.IsEmpty() || !FPaths::FileExists(NormalizedFilePath))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s cannot load runtime image because file is missing: %s"), *GetName(), *NormalizedFilePath);
		return false;
	}

	const FString Extension = FPaths::GetExtension(NormalizedFilePath, false).ToLower();
	const bool bSupportedExtension = Extension == TEXT("jpg") || Extension == TEXT("jpeg") || Extension == TEXT("png");
	if (!bSupportedExtension)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s cannot load unsupported runtime image format: %s"), *GetName(), *NormalizedFilePath);
		return false;
	}

	TArray<FColor> DecodedPixels;
	int32 DecodedWidth = 0;
	int32 DecodedHeight = 0;
	if (!DecodePhotoImageFromFile(NormalizedFilePath, MaximumRuntimeTextureDimension, DecodedPixels, DecodedWidth, DecodedHeight))
	{
		return false;
	}

	return ApplyDecodedRuntimeImage(NormalizedFilePath, MoveTemp(DecodedPixels), DecodedWidth, DecodedHeight);
}

bool AMemoryPhotoActor::ReadImageDimensions(const FString& FilePath, int32& OutWidth, int32& OutHeight)
{
	FString NormalizedFilePath = FilePath;
	NormalizedFilePath.TrimStartAndEndInline();
	FPaths::NormalizeFilename(NormalizedFilePath);
	return ReadImageDimensionsFromFile(NormalizedFilePath, OutWidth, OutHeight);
}

void AMemoryPhotoActor::GetDisplaySizeForAspect(float AspectRatio, float& OutWidth, float& OutHeight) const
{
	const float SafeAspect = FMath::Max(AspectRatio, 0.01f);
	const float SafeTolerance = FMath::Max(SquareAspectTolerance, 0.0f);

	float Width;
	float Height;
	if (SafeAspect < 1.0f - SafeTolerance)
	{
		Height = FMath::Max(PortraitDisplayHeight, 0.01f);
		Width = Height * SafeAspect;
	}
	else if (SafeAspect > 1.0f + SafeTolerance)
	{
		Height = FMath::Max(LandscapeDisplayHeight, 0.01f);
		Width = Height * SafeAspect;
	}
	else
	{
		Width = FMath::Max(SquareDisplaySize, 0.01f);
		Height = Width;
	}

	const float SafeMinimumWidth = FMath::Max(MinimumDisplayWidth, 0.0f);
	const float SafeMaximumWidth = MaximumDisplayWidth > 0.0f ? FMath::Max(MaximumDisplayWidth, SafeMinimumWidth) : 0.0f;
	const float SafeMaximumHeight = FMath::Max(MaximumDisplayHeight, 0.0f);
	if (SafeMinimumWidth > 0.0f && Width < SafeMinimumWidth)
	{
		Width = SafeMinimumWidth;
		Height = Width / SafeAspect;
	}
	if (SafeMaximumWidth > 0.0f && Width > SafeMaximumWidth)
	{
		Width = SafeMaximumWidth;
		Height = Width / SafeAspect;
	}
	if (SafeMaximumHeight > 0.0f && Height > SafeMaximumHeight)
	{
		Height = SafeMaximumHeight;
		Width = Height * SafeAspect;
	}

	OutWidth = Width;
	OutHeight = Height;
}

void AMemoryPhotoActor::ApplyAspectRatioHint(float AspectRatio)
{
	const float SafeAspect = FMath::Max(AspectRatio, 0.01f);
	// Store as a nominal pixel size so ApplyDisplaySizeFromLoadedImage classifies orientation.
	LoadedImageWidth = FMath::RoundToInt(SafeAspect * 1000.0f);
	LoadedImageHeight = 1000;
	LoadedAspectRatio = SafeAspect;
	ApplyDisplaySizeFromLoadedImage();
}

bool AMemoryPhotoActor::PrepareFromFile(const FString& FilePath)
{
	FString NormalizedFilePath = FilePath;
	NormalizedFilePath.TrimStartAndEndInline();
	FPaths::NormalizeFilename(NormalizedFilePath);

	int32 HeaderWidth = 0;
	int32 HeaderHeight = 0;
	if (!ReadImageDimensionsFromFile(NormalizedFilePath, HeaderWidth, HeaderHeight))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s could not read image dimensions from: %s"), *GetName(), *NormalizedFilePath);
		return false;
	}

	LoadedFilePath = NormalizedFilePath;
	LoadedImageWidth = FMath::Max(HeaderWidth, 1);
	LoadedImageHeight = FMath::Max(HeaderHeight, 1);
	LoadedAspectRatio = static_cast<float>(LoadedImageWidth) / static_cast<float>(LoadedImageHeight);
	ApplyDisplaySizeFromLoadedImage();
	PopulateMetadataFromFilePath(NormalizedFilePath);
	return true;
}

void AMemoryPhotoActor::PopulateMetadataFromFilePath(const FString& FilePath)
{
	// Title: the filename without its extension, with underscores/hyphens opened into spaces.
	// Nothing upstream authors a per-photo title, so the filename is the closest thing to one -
	// whatever the visitor (or their camera) named the memory when it was saved.
	FString BaseName = FPaths::GetBaseFilename(FilePath);
	BaseName.ReplaceInline(TEXT("_"), TEXT(" "));
	BaseName.ReplaceInline(TEXT("-"), TEXT(" "));
	BaseName.TrimStartAndEndInline();
	PhotoTitle = BaseName.IsEmpty() ? FText::FromString(TEXT("Untitled Memory")) : FText::FromString(BaseName);

	// Date: the file's own modification time on disk. This is the file's mtime, not its EXIF
	// capture date - only orientation is parsed out of EXIF today (see ReadJpegExifOrientation)
	// - so a copied or re-saved file shows when it landed on disk rather than when it was taken.
	PhotoDate = FText::GetEmpty();
	const FDateTime Timestamp = IFileManager::Get().GetTimeStamp(*FilePath);
	if (Timestamp != FDateTime::MinValue())
	{
		PhotoDate = FText::FromString(Timestamp.ToString(TEXT("%Y-%m-%d")));
	}

	// No source for either of these yet.
	PhotoLocation = FText::GetEmpty();
	PhotoCaption = FText::GetEmpty();

	UpdateMetadataText();
	FMemoryPhotoPrintMotionState::UpdateBackText(*this);
}

void AMemoryPhotoActor::LoadImageFromFileAsync(const FString& FilePath, int32 MaximumRuntimeTextureDimension)
{
	if (bTextureLoadInFlight)
	{
		return;
	}

	FString NormalizedFilePath = FilePath;
	NormalizedFilePath.TrimStartAndEndInline();
	FPaths::NormalizeFilename(NormalizedFilePath);

	if (NormalizedFilePath.IsEmpty() || !FPaths::FileExists(NormalizedFilePath))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s cannot load runtime image because file is missing: %s"), *GetName(), *NormalizedFilePath);
		return;
	}

	// Covers the full-res load that follows an AssignPhotoIndex from Next/Prev navigation,
	// which goes straight here rather than through PrepareFromFile - without this the info
	// panel would keep showing the previous photo's title/date until something else happened
	// to touch PrepareFromFile again.
	if (LoadedFilePath != NormalizedFilePath)
	{
		PopulateMetadataFromFilePath(NormalizedFilePath);
	}

	bTextureLoadInFlight = true;
	TWeakObjectPtr<AMemoryPhotoActor> WeakThis(this);
	const int32 SafeMaximumDimension = FMath::Max(MaximumRuntimeTextureDimension, 1);

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [WeakThis, NormalizedFilePath, SafeMaximumDimension]()
	{
		TArray<FColor> DecodedPixels;
		int32 DecodedWidth = 0;
		int32 DecodedHeight = 0;
		const bool bDecodeSuccess = DecodePhotoImageFromFile(NormalizedFilePath, SafeMaximumDimension, DecodedPixels, DecodedWidth, DecodedHeight);

		AsyncTask(ENamedThreads::GameThread, [WeakThis, NormalizedFilePath, DecodedPixels = MoveTemp(DecodedPixels), DecodedWidth, DecodedHeight, bDecodeSuccess]() mutable
		{
			AMemoryPhotoActor* Photo = WeakThis.Get();
			if (!Photo)
			{
				return;
			}

			Photo->bTextureLoadInFlight = false;
			if (bDecodeSuccess)
			{
				Photo->ApplyDecodedRuntimeImage(NormalizedFilePath, MoveTemp(DecodedPixels), DecodedWidth, DecodedHeight);
			}
			else
			{
				UE_LOG(LogMemoryRoom, Warning, TEXT("%s failed to decode runtime image asynchronously: %s"), *Photo->GetName(), *NormalizedFilePath);
			}
		});
	});
}

bool AMemoryPhotoActor::ApplyDecodedRuntimeImage(const FString& NormalizedFilePath, TArray<FColor> DecodedPixels, int32 DecodedWidth, int32 DecodedHeight)
{
	if (!PhotoMesh)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s cannot apply runtime image because PhotoMesh is missing."), *GetName());
		return false;
	}

	if (!DynamicMaterial)
	{
		DynamicMaterial = PhotoMesh->CreateDynamicMaterialInstance(0);
		LastAppliedMaterialOpacity = -1.0f;
		LastAppliedMaterialBlurAmount = -1.0f;
		LastAppliedMaterialBrightness = -1.0f;
	}
	if (!DynamicMaterial)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s cannot apply runtime image because no dynamic material could be created."), *GetName());
		return false;
	}
	if (PhotoTextureParameterName.IsNone())
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s cannot apply runtime image because texture parameter name is None."), *GetName());
		return false;
	}

	UTexture* ExistingTexture = nullptr;
	if (!DynamicMaterial->GetTextureParameterValue(PhotoTextureParameterName, ExistingTexture))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s material is missing texture parameter '%s'. Add it to the photo material instance/master."), *GetName(), *PhotoTextureParameterName.ToString());
		return false;
	}

	SetAveragePhotoColor(ComputeAveragePhotoColor(DecodedPixels));

	UTexture2D* NewRuntimeTexture = UTexture2D::CreateTransient(DecodedWidth, DecodedHeight, PF_B8G8R8A8);
	if (!NewRuntimeTexture || !NewRuntimeTexture->GetPlatformData() || NewRuntimeTexture->GetPlatformData()->Mips.Num() == 0)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s failed to create transient texture for: %s"), *GetName(), *NormalizedFilePath);
		return false;
	}

	NewRuntimeTexture->SRGB = true;
	NewRuntimeTexture->NeverStream = true;
	NewRuntimeTexture->Filter = TF_Trilinear;
	NewRuntimeTexture->LODGroup = TEXTUREGROUP_UI;
	FTexture2DMipMap& Mip = NewRuntimeTexture->GetPlatformData()->Mips[0];
	void* TextureData = Mip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(TextureData, DecodedPixels.GetData(), DecodedPixels.Num() * sizeof(FColor));
	Mip.BulkData.Unlock();
	NewRuntimeTexture->UpdateResource();

	return ApplyRuntimeTexture(NormalizedFilePath, NewRuntimeTexture, DecodedWidth, DecodedHeight);
}

bool AMemoryPhotoActor::ApplyRuntimeTexture(const FString& SourceId, UTexture2D* Texture, int32 TextureWidth, int32 TextureHeight)
{
	if (!Texture || TextureWidth <= 0 || TextureHeight <= 0 || !PhotoMesh)
	{
		return false;
	}
	if (!DynamicMaterial)
	{
		DynamicMaterial = PhotoMesh->CreateDynamicMaterialInstance(0);
		LastAppliedMaterialOpacity = -1.0f;
		LastAppliedMaterialBlurAmount = -1.0f;
		LastAppliedMaterialBrightness = -1.0f;
	}
	if (!DynamicMaterial || PhotoTextureParameterName.IsNone())
	{
		return false;
	}
	UTexture* ExistingTexture = nullptr;
	if (!DynamicMaterial->GetTextureParameterValue(PhotoTextureParameterName, ExistingTexture))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s material is missing texture parameter '%s'. Add it to the photo material instance/master."), *GetName(), *PhotoTextureParameterName.ToString());
		return false;
	}

	Texture->SRGB = true;
	Texture->Filter = TF_Trilinear;
	Texture->LODGroup = TEXTUREGROUP_UI;
	RuntimeTexture = Texture;
	LoadedImageWidth = TextureWidth;
	LoadedImageHeight = TextureHeight;
	LoadedAspectRatio = static_cast<float>(TextureWidth) / static_cast<float>(TextureHeight);
	LoadedFilePath = SourceId;
	DynamicMaterial->SetTextureParameterValue(PhotoTextureParameterName, RuntimeTexture);
	// A pooled photo may have had its material rebuilt when it was recycled, which clears
	// the cached emissive. Re-assert it here so the glow survives a photo swap instead of
	// waiting for the next time-of-day change.
	SetPhotoBrightness(PhotoBrightness);
	ApplyFrameStyleToMaterial();
	ApplyDisplaySizeFromLoadedImage();
	// A face-down print turns itself face-up now that it has a picture.
	FMemoryPhotoPrintMotionState::OnTextureApplied(*this);
	return true;
}

void AMemoryPhotoActor::UnloadRuntimeTexture()
{
	if (!RuntimeTexture)
	{
		return;
	}

	if (DynamicMaterial && !PhotoTextureParameterName.IsNone())
	{
		DynamicMaterial->SetTextureParameterValue(PhotoTextureParameterName, nullptr);
	}

	RuntimeTexture = nullptr;
}

void AMemoryPhotoActor::SetHovered(bool bNewHovered)
{
	if (bHovered == bNewHovered)
	{
		return;
	}

	EnsureOriginalTransformStored();
	bHovered = bNewHovered;
	UpdateHoverFeedback();
	RebuildTargetTransform();
}

void AMemoryPhotoActor::SetHoverSourceLocation(const FVector& SourceLocation)
{
	HoverSourceLocation = SourceLocation;
	bHasHoverSourceLocation = true;

	if (bHovered && !bExpanded)
	{
		RebuildTargetTransform(false);
	}
}

void AMemoryPhotoActor::SetLayoutTransform(const FTransform& NewLayoutTransform, float CurrentScrollOffset)
{
	LayoutTransform = NewLayoutTransform;
	OriginalTransform = NewLayoutTransform;
	LastLayoutScrollOffset = CurrentScrollOffset;
	bHasStoredOriginalTransform = true;

	// Held, flying home, settling or placed: the print drives itself; only the layout is stored.
	if (FMemoryPhotoPrintMotionState::OnLayoutTransform(*this))
	{
		return;
	}

	if (bExpanded)
	{
		return;
	}

	if (bHovered)
	{
		RebuildTargetTransform(false);
		return;
	}

	TargetTransform = LayoutTransform;
	AnimationStartTransform = LayoutTransform;
	AnimationElapsed = 0.0f;
	bAnimating = false;
	bHoverFollowing = false;
	SetActorTransform(LayoutTransform, false, nullptr, ETeleportType::TeleportPhysics);
	FMemoryPhotoPrintMotionState::ApplyRestPose(*this);
	UpdateTickEnabled();
}

void AMemoryPhotoActor::Expand(const FTransform& InTargetTransform)
{
	ExpandWithScale(InTargetTransform, ExpandedScale);
}

void AMemoryPhotoActor::ExpandWithScale(const FTransform& InTargetTransform, float ScaleMultiplier)
{
	EnsureOriginalTransformStored();

	bHovered = false;
	UpdateHoverFeedback();
	bExpanded = true;
	bPendingCollapse = false;
	bPendingMetadataFadeIn = true;
	StartMetadataFade(false);
	UpdateExpandedTargetTransform(InTargetTransform, ScaleMultiplier, false);
}

void AMemoryPhotoActor::UpdateExpandedTargetTransform(const FTransform& InTargetTransform, float ScaleMultiplier, bool bSnapToTarget)
{
	EnsureOriginalTransformStored();

	const FVector DesiredPhotoCenter = InTargetTransform.GetLocation();
	FTransform ExpandedTarget = InTargetTransform;
	ExpandedTarget.SetScale3D(OriginalTransform.GetScale3D() * FMath::Max(ScaleMultiplier, 0.01f));

	// Treat the incoming target location as the desired center of the visible photo,
	// not the actor pivot. Some photo meshes/blueprints have a pivot offset, which
	// otherwise leaves the grabbed/expanded image above or below the intended target.
	const FVector PhotoCenterOffset = ExpandedTarget.TransformVector(GetPhotoVisualCenterLocal());
	ExpandedTarget.SetLocation(DesiredPhotoCenter - PhotoCenterOffset);

	if (bSnapToTarget)
	{
		TargetTransform = ExpandedTarget;
		AnimationStartTransform = ExpandedTarget;
		AnimationElapsed = 0.0f;
		bAnimating = false;
		SetActorTransform(ExpandedTarget, false, nullptr, ETeleportType::TeleportPhysics);
		if (bPendingMetadataFadeIn)
		{
			bPendingMetadataFadeIn = false;
			StartMetadataFade(true);
		}
		UpdateTickEnabled();
		return;
	}

	StartAnimatingTo(ExpandedTarget);
}

void AMemoryPhotoActor::Collapse()
{
	if (!bHasStoredOriginalTransform)
	{
		return;
	}
	// A photo at the viewing spot goes home through the throw path, which clears its state
	// (and lands back here, flag cleared, when there is no print motion).
	if (bThrownToView || bThrowFlying)
	{
		SendThrownHome();
		return;
	}

	bHovered = false;
	UpdateHoverFeedback();
	bTakenFromView = false;
	bPendingCollapse = true;
	bPendingMetadataFadeIn = false;
	StartMetadataFade(false);
	StartAnimatingTo(LayoutTransform);
}

void AMemoryPhotoActor::ToggleExpanded(const FTransform& InTargetTransform)
{
	if (bExpanded)
	{
		Collapse();
	}
	else
	{
		Expand(InTargetTransform);
	}
}

void AMemoryPhotoActor::AssignPhotoIndex(int32 NewPhotoIndex)
{
	if (AssignedPhotoIndex == NewPhotoIndex)
	{
		return;
	}

	if (AssignedPhotoIndex != INDEX_NONE)
	{
		UnloadRuntimeTexture();
		LoadedFilePath.Reset();
		bTextureLoadInFlight = false;
	}
	AssignedPhotoIndex = NewPhotoIndex;
	OnAssignedPhotoIndexChanged(NewPhotoIndex);
}

void AMemoryPhotoActor::AssignAndroidMediaStoreRecord(int32 LogicalPhotoIndex, const FString& StableMediaId, const FString& ContentUri, int32 CorrectedWidth, int32 CorrectedHeight)
{
	const bool bChanged = AssignedPhotoIndex != LogicalPhotoIndex || AssignedStableMediaId != StableMediaId || AssignedContentUri != ContentUri;

	// The gallery re-asserts the record for every visible photo every frame. Without this
	// early out we re-ran ApplyDisplaySizeFromLoadedImage (and its component rescales) on
	// each of them, every frame, for an assignment that had not actually changed.
	const int32 SafeWidth = FMath::Max(CorrectedWidth, 1);
	const int32 SafeHeight = FMath::Max(CorrectedHeight, 1);
	if (!bChanged && LoadedImageWidth == SafeWidth && LoadedImageHeight == SafeHeight)
	{
		return;
	}

	if (bChanged)
	{
		++AssignmentGeneration;
		UnloadRuntimeTexture();
		bTextureLoadInFlight = false;
	}

	AssignedStableMediaId = StableMediaId;
	AssignedContentUri = ContentUri;
	LoadedFilePath = ContentUri;
	LoadedImageWidth = SafeWidth;
	LoadedImageHeight = SafeHeight;
	LoadedAspectRatio = static_cast<float>(LoadedImageWidth) / static_cast<float>(LoadedImageHeight);
	ApplyDisplaySizeFromLoadedImage();
	if (bChanged)
	{
		// A content:// URI isn't a real filesystem path - IFileManager's timestamp lookup just
		// fails on it and PhotoDate stays empty, which UpdateMetadataText already handles.
		PopulateMetadataFromFilePath(ContentUri);
	}

	if (bChanged)
	{
		OnAssignedPhotoIndexChanged(LogicalPhotoIndex);
	}
}

void AMemoryPhotoActor::ApplyViewingWindowState(float Opacity, float ScaleMultiplier, bool bInteractive, float BlurAmount)
{
	const float ClampedOpacity = FMath::Clamp(Opacity, 0.0f, 1.0f);
	const float ClampedBlurAmount = FMath::Max(BlurAmount, 0.0f);
	static_cast<void>(ScaleMultiplier);
	const bool bVisible = ClampedOpacity > KINDA_SMALL_NUMBER;

	SetActorHiddenInGame(!bVisible);
	if (!bVisible || !bInteractive)
	{
		SetHovered(false);
	}

	if (PhotoMesh)
	{
		PhotoMesh->SetCollisionEnabled(bVisible && bInteractive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}

	// The gallery pushes this state every frame for every visible photo. Each
	// SetScalarParameterValue dirties the material instance and queues a render-thread
	// update, so only write when a value actually moved. Scrolling changes opacity
	// smoothly and will still update; a photo sitting still costs nothing.
	if (DynamicMaterial
		&& (!FMath::IsNearlyEqual(ClampedOpacity, LastAppliedMaterialOpacity)
			|| !FMath::IsNearlyEqual(ClampedBlurAmount, LastAppliedMaterialBlurAmount)))
	{
		LastAppliedMaterialOpacity = ClampedOpacity;
		LastAppliedMaterialBlurAmount = ClampedBlurAmount;
		DynamicMaterial->SetScalarParameterValue(TEXT("Opacity"), ClampedOpacity);
		DynamicMaterial->SetScalarParameterValue(TEXT("Alpha"), ClampedOpacity);
		DynamicMaterial->SetScalarParameterValue(TEXT("Blur"), ClampedBlurAmount);
		DynamicMaterial->SetScalarParameterValue(TEXT("BlurAmount"), ClampedBlurAmount);
		DynamicMaterial->SetScalarParameterValue(TEXT("ThreadBlur"), ClampedBlurAmount);
	}

	FMemoryPhotoPrintMotionState::OnOpacity(*this, ClampedOpacity);

	// Visibility just changed, and drift only runs on visible photos.
	UpdateTickEnabled();
}

void AMemoryPhotoActor::SetPhotoBrightness(float NewBrightness)
{
	PhotoBrightness = FMath::Max(NewBrightness, 0.0f);

	// Same reasoning as the viewing-window state: the manager pushes this to every visible
	// photo, so only touch the material when the value actually moved.
	if (!DynamicMaterial
		|| PhotoBrightnessParameterName.IsNone()
		|| FMath::IsNearlyEqual(PhotoBrightness, LastAppliedMaterialBrightness))
	{
		return;
	}

	LastAppliedMaterialBrightness = PhotoBrightness;
	DynamicMaterial->SetScalarParameterValue(PhotoBrightnessParameterName, PhotoBrightness);
}

void AMemoryPhotoActor::SetFrameStyle(FLinearColor FrameTint, float EdgeWidth)
{
	FrameTintColor = FrameTint;
	FrameEdgeWidth = FMath::Clamp(EdgeWidth, 0.0f, 0.5f);
	ApplyFrameStyleToMaterial();
}

void AMemoryPhotoActor::ApplyThemeUI(const FMemoryRoomWristUIStyle& Style, UMaterialInterface* HoverFrame, UMaterialInterface* GlassPanel)
{
	if (HoverFrame && (!HoverFrameMaterial || bHoverFrameMaterialFromTheme))
	{
		HoverFrameMaterial = HoverFrame;
		bHoverFrameMaterialFromTheme = true;
	}
	if (GlassPanel && (!MetadataPanelMaterial || bMetadataPanelMaterialFromTheme))
	{
		MetadataPanelMaterial = GlassPanel;
		bMetadataPanelMaterialFromTheme = true;
		if (MetadataPanelMesh)
		{
			// Shared instance, applied directly: see the note in BeginPlay.
			MetadataPanelMesh->SetMaterial(0, GlassPanel);
			DynamicMetadataPanelMaterial = nullptr;
		}
	}

	MetadataTextColor = Style.LabelColor.ToFColor(true);
	MetadataTitleColor = Style.TitleColor.ToFColor(true);

	UpdateHoverFeedback();
	SetMetadataAlpha(MetadataAlpha);
}

void AMemoryPhotoActor::ApplyFrameStyleToMaterial()
{
	if (!DynamicMaterial)
	{
		return;
	}

	// Same "spray the names, the material takes what it knows" approach the viewing-window
	// state uses. A material without these parameters silently ignores the writes.
	if (!FrameTintColorParameterName.IsNone())
	{
		DynamicMaterial->SetVectorParameterValue(FrameTintColorParameterName, FrameTintColor);
	}
	if (!FrameEdgeWidthParameterName.IsNone())
	{
		DynamicMaterial->SetScalarParameterValue(FrameEdgeWidthParameterName, FrameEdgeWidth);
	}
}

void AMemoryPhotoActor::SetAveragePhotoColor(const FLinearColor& NewAverageColor)
{
	AveragePhotoColor = NewAverageColor;
	if (GlowLight && bGlowLightEnabled)
	{
		GlowLight->SetLightColor(AveragePhotoColor);
	}
}

void AMemoryPhotoActor::SetGlowLightEnabled(bool bEnabled, float Intensity)
{
	if (!GlowLight)
	{
		return;
	}

	const float SafeIntensity = bEnabled ? FMath::Max(Intensity, 0.0f) : 0.0f;
	if (bGlowLightEnabled == bEnabled && FMath::IsNearlyEqual(SafeIntensity, LastAppliedGlowIntensity))
	{
		return;
	}

	bGlowLightEnabled = bEnabled;
	LastAppliedGlowIntensity = SafeIntensity;

	if (bEnabled)
	{
		GlowLight->SetLightColor(AveragePhotoColor);
		GlowLight->SetIntensity(SafeIntensity);
	}
	GlowLight->SetVisibility(bEnabled);
}

void AMemoryPhotoActor::EnsureOriginalTransformStored()
{
	if (!bHasStoredOriginalTransform)
	{
		LayoutTransform = GetActorTransform();
		OriginalTransform = LayoutTransform;
		TargetTransform = LayoutTransform;
		bHasStoredOriginalTransform = true;
	}
}

FTransform AMemoryPhotoActor::BuildHoverTargetTransform() const
{
	FTransform NewTarget = LayoutTransform;
	if (bHovered)
	{
		if (bEnableHoverScale)
		{
			NewTarget.SetScale3D(LayoutTransform.GetScale3D() * HoverScaleMultiplier);
		}

		if (bEnableHoverOffset && bHasHoverSourceLocation && HoverOffset > 0.0f)
		{
			const FVector DirectionToSource = (HoverSourceLocation - LayoutTransform.GetLocation()).GetSafeNormal();
			if (!DirectionToSource.IsNearlyZero())
			{
				NewTarget.SetLocation(LayoutTransform.GetLocation() + DirectionToSource * HoverOffset);
			}
		}
	}
	return NewTarget;
}

void AMemoryPhotoActor::RebuildTargetTransform(bool bStartNewAnimation)
{
	EnsureOriginalTransformStored();

	if (bExpanded || FMemoryPhotoPrintMotionState::OwnsTransform(*this))
	{
		return;
	}

	const FTransform NewTarget = BuildHoverTargetTransform();
	if (bEnableHoverLayoutDebugLogging && bHovered)
	{
		UE_LOG(LogMemoryRoom, Log, TEXT("HoverLayout PhotoIndex=%d ScrollOffset=%.3f LayoutLocation=%s HoverTargetLocation=%s ActorLocation=%s"),
			AssignedPhotoIndex,
			LastLayoutScrollOffset,
			*LayoutTransform.GetLocation().ToCompactString(),
			*NewTarget.GetLocation().ToCompactString(),
			*GetActorLocation().ToCompactString());
	}

	if (bStartNewAnimation)
	{
		StartAnimatingTo(NewTarget);
	}
	else
	{
		TargetTransform = NewTarget;
		bHoverFollowing = true;
		UpdateTickEnabled();
	}
}

FVector AMemoryPhotoActor::GetPhotoVisualCenterLocal() const
{
	if (!PhotoMesh)
	{
		return FVector::ZeroVector;
	}

	FVector LocalBoundsMin = FVector::ZeroVector;
	FVector LocalBoundsMax = FVector::ZeroVector;
	PhotoMesh->GetLocalBounds(LocalBoundsMin, LocalBoundsMax);
	const FVector ComponentLocalCenter = (LocalBoundsMin + LocalBoundsMax) * 0.5f;
	return PhotoMesh->GetRelativeTransform().TransformPosition(ComponentLocalCenter);
}

float AMemoryPhotoActor::GetPhotoVisualHalfWidthLocal() const
{
	return GetDisplayWidth() * 0.5f;
}

float AMemoryPhotoActor::GetDisplayWidth() const
{
	return FMath::Max(DisplayWidth, 0.01f);
}

float AMemoryPhotoActor::GetDisplayHeight() const
{
	return FMath::Max(DisplayHeight, 0.01f);
}

void AMemoryPhotoActor::ApplyDisplaySizeFromLoadedImage()
{
	if (!PhotoMesh)
	{
		PhotoMeshAspectScale = FVector::OneVector;
		BaseVisualScale = FVector::OneVector;
		DisplayWidth = SquareDisplaySize;
		DisplayHeight = SquareDisplaySize;
		return;
	}

	float AspectRatio = LoadedAspectRatio;
	if (AspectRatio <= 0.0f)
	{
		UTexture* PhotoTexture = nullptr;
		if (DynamicMaterial && !PhotoTextureParameterName.IsNone())
		{
			DynamicMaterial->GetTextureParameterValue(PhotoTextureParameterName, PhotoTexture);
		}

		const UTexture2D* PhotoTexture2D = Cast<UTexture2D>(PhotoTexture);
		if (!PhotoTexture2D || PhotoTexture2D->GetSizeY() <= 0)
		{
			return;
		}
		AspectRatio = static_cast<float>(PhotoTexture2D->GetSizeX()) / static_cast<float>(PhotoTexture2D->GetSizeY());
	}

	const float SafeTolerance = FMath::Max(SquareAspectTolerance, 0.0f);
	if (AspectRatio < 1.0f - SafeTolerance)
	{
		PhotoOrientation = EMemoryPhotoOrientation::Portrait;
	}
	else if (AspectRatio > 1.0f + SafeTolerance)
	{
		PhotoOrientation = EMemoryPhotoOrientation::Landscape;
	}
	else
	{
		PhotoOrientation = EMemoryPhotoOrientation::Square;
	}

	float CalculatedDisplayWidth = SquareDisplaySize;
	float CalculatedDisplayHeight = SquareDisplaySize;
	if (PhotoOrientation == EMemoryPhotoOrientation::Landscape)
	{
		CalculatedDisplayHeight = FMath::Max(LandscapeDisplayHeight, 0.01f);
		CalculatedDisplayWidth = CalculatedDisplayHeight * AspectRatio;
	}
	else if (PhotoOrientation == EMemoryPhotoOrientation::Portrait)
	{
		CalculatedDisplayHeight = FMath::Max(PortraitDisplayHeight, 0.01f);
		CalculatedDisplayWidth = CalculatedDisplayHeight * AspectRatio;
	}
	else
	{
		CalculatedDisplayWidth = FMath::Max(SquareDisplaySize, 0.01f);
		CalculatedDisplayHeight = CalculatedDisplayWidth;
	}

	const float SafeMinimumWidth = FMath::Max(MinimumDisplayWidth, 0.0f);
	const float SafeMaximumWidth = MaximumDisplayWidth > 0.0f ? FMath::Max(MaximumDisplayWidth, SafeMinimumWidth) : 0.0f;
	const float SafeMaximumHeight = FMath::Max(MaximumDisplayHeight, 0.0f);
	if (SafeMinimumWidth > 0.0f && CalculatedDisplayWidth < SafeMinimumWidth)
	{
		CalculatedDisplayWidth = SafeMinimumWidth;
		CalculatedDisplayHeight = CalculatedDisplayWidth / AspectRatio;
	}
	if (SafeMaximumWidth > 0.0f && CalculatedDisplayWidth > SafeMaximumWidth)
	{
		CalculatedDisplayWidth = SafeMaximumWidth;
		CalculatedDisplayHeight = CalculatedDisplayWidth / AspectRatio;
	}
	if (SafeMaximumHeight > 0.0f && CalculatedDisplayHeight > SafeMaximumHeight)
	{
		CalculatedDisplayHeight = SafeMaximumHeight;
		CalculatedDisplayWidth = CalculatedDisplayHeight * AspectRatio;
	}

	FVector LocalBoundsMin = FVector::ZeroVector;
	FVector LocalBoundsMax = FVector::ZeroVector;
	PhotoMesh->GetLocalBounds(LocalBoundsMin, LocalBoundsMax);
	const float NativeWidth = FMath::Max(LocalBoundsMax.X - LocalBoundsMin.X, KINDA_SMALL_NUMBER);
	const float NativeHeight = FMath::Max(LocalBoundsMax.Y - LocalBoundsMin.Y, KINDA_SMALL_NUMBER);

	FVector NewVisualScale = PhotoMesh->GetRelativeScale3D();
	NewVisualScale.X = CalculatedDisplayWidth / NativeWidth;
	NewVisualScale.Y = CalculatedDisplayHeight / NativeHeight;
	PhotoMeshAspectScale = NewVisualScale;
	BaseVisualScale = NewVisualScale;
	DisplayWidth = CalculatedDisplayWidth;
	DisplayHeight = CalculatedDisplayHeight;
	PhotoMesh->SetRelativeScale3D(BaseVisualScale);
	FMemoryPhotoPrintMotionState::LayoutPaper(*this, false);

	if (!LoadedFilePath.IsEmpty())
	{
		UE_LOG(LogMemoryRoom, Log, TEXT("%s runtime image display: file='%s', pixels=%dx%d, aspect=%.4f, orientation=%s, display=%.3fx%.3f"),
			*GetName(), *LoadedFilePath, LoadedImageWidth, LoadedImageHeight, AspectRatio, LexToString(PhotoOrientation), DisplayWidth, DisplayHeight);
	}
}

void AMemoryPhotoActor::UpdatePhotoMeshAspectRatio()
{
	ApplyDisplaySizeFromLoadedImage();
}

void AMemoryPhotoActor::StartAnimatingTo(const FTransform& NewTargetTransform)
{
	TargetTransform = NewTargetTransform;
	AnimationStartTransform = GetActorTransform();
	AnimationElapsed = 0.0f;
	const bool bAlreadyAtTarget = FVector::DistSquared(AnimationStartTransform.GetLocation(), TargetTransform.GetLocation()) <= FMath::Square(PositionTolerance)
		&& AnimationStartTransform.GetRotation().AngularDistance(TargetTransform.GetRotation()) <= FMath::DegreesToRadians(RotationTolerance)
		&& FVector::DistSquared(AnimationStartTransform.GetScale3D(), TargetTransform.GetScale3D()) <= FMath::Square(ScaleTolerance);
	if (bAlreadyAtTarget)
	{
		SetActorTransform(TargetTransform, false, nullptr, ETeleportType::TeleportPhysics);
		bAnimating = false;
		bHoverFollowing = false;
		if (bPendingCollapse)
		{
			bPendingCollapse = false;
			bExpanded = false;
		}
		if (bPendingMetadataFadeIn)
		{
			bPendingMetadataFadeIn = false;
			StartMetadataFade(true);
		}
		UpdateTickEnabled();
		return;
	}

	bAnimating = true;
	bHoverFollowing = false;
	UpdateTickEnabled();
}

void AMemoryPhotoActor::UpdateHoverFeedback()
{
	const bool bActiveHover = bHovered && !bExpanded;
	if (DynamicMaterial && bUseMaterialHover)
	{
		DynamicMaterial->SetScalarParameterValue(HoverAmountParameterName, bActiveHover ? HoverAmount : 0.0f);
		DynamicMaterial->SetScalarParameterValue(EmissiveStrengthParameterName, bActiveHover ? HoverEmissiveStrength : 0.0f);
	}

	if (PhotoMesh)
	{
		PhotoMesh->SetRenderCustomDepth(bEnableHoverOutline && bActiveHover);
		PhotoMesh->SetCustomDepthStencilValue(FMath::Clamp(HoverCustomDepthStencilValue, 0, 255));
	}

	if (HoverFrameMesh)
	{
		// No material means no halo - only show the frame when one has been assigned.
		HoverFrameMesh->SetHiddenInGame(!bActiveHover || HoverFrameMaterial == nullptr);
		HoverFrameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, HoverFrameDepthOffset));
		HoverFrameMesh->SetRelativeScale3D(HoverFrameScale);
		if (HoverFrameMaterial)
		{
			HoverFrameMesh->SetMaterial(0, HoverFrameMaterial);
		}
	}
	FMemoryPhotoPrintMotionState::FitHoverFrame(*this);
}

void AMemoryPhotoActor::UpdateMetadataText()
{
	if (TitleText)
	{
		const FText Title = PhotoTitle.IsEmpty() ? FText::FromString(TEXT("Untitled Memory")) : PhotoTitle;
		TitleText->SetText(IsPanoramaCandidate() ? FText::Format(NSLOCTEXT("MemoryPhoto", "PanoramaTitle", "360 | {0}"), Title) : Title);
	}
	if (DateText)
	{
		DateText->SetText(PhotoDate.IsEmpty() ? FText::GetEmpty() : FText::Format(NSLOCTEXT("MemoryPhoto", "DateLine", "Date: {0}"), PhotoDate));
	}
	if (LocationText)
	{
		LocationText->SetText(PhotoLocation.IsEmpty() ? FText::GetEmpty() : FText::Format(NSLOCTEXT("MemoryPhoto", "LocationLine", "Location: {0}"), PhotoLocation));
	}
	if (CaptionText)
	{
		CaptionText->SetText(PhotoCaption);
	}
}

void AMemoryPhotoActor::SetMetadataAlpha(float Alpha)
{
	MetadataAlpha = bShowMetadataPanel ? FMath::Clamp(Alpha, 0.0f, 1.0f) : 0.0f;
	const bool bVisible = MetadataAlpha > KINDA_SMALL_NUMBER;
	if (MetadataRoot)
	{
		MetadataRoot->SetHiddenInGame(!bVisible, true);
	}

	const uint8 Alpha8 = static_cast<uint8>(FMath::RoundToInt(MetadataAlpha * 255.0f));
	FColor TextColor = MetadataTextColor;
	TextColor.A = Alpha8;
	FColor TitleColor = MetadataTitleColor;
	TitleColor.A = Alpha8;
	UTextRenderComponent* TextComponents[] = { TitleText, DateText, LocationText, CaptionText };
	for (UTextRenderComponent* TextComponent : TextComponents)
	{
		if (TextComponent)
		{
			TextComponent->SetTextRenderColor(TextComponent == TitleText ? TitleColor : TextColor);
			TextComponent->SetHiddenInGame(!bVisible);
		}
	}

	if (MetadataPanelMesh)
	{
		MetadataPanelMesh->SetHiddenInGame(!bVisible);
		MetadataPanelMesh->SetRelativeScale3D(MetadataPanelScale * FMath::Lerp(0.98f, 1.0f, MetadataAlpha));
	}
	if (DynamicMetadataPanelMaterial && !MetadataPanelOpacityParameterName.IsNone())
	{
		DynamicMetadataPanelMaterial->SetScalarParameterValue(MetadataPanelOpacityParameterName, MetadataAlpha);
		DynamicMetadataPanelMaterial->SetScalarParameterValue(TEXT("Alpha"), MetadataAlpha);
	}
}

void AMemoryPhotoActor::StartMetadataFade(bool bFadeIn)
{
	if (!bShowMetadataPanel)
	{
		// Panel disabled: keep it fully hidden and never animate it in.
		bMetadataFading = false;
		bPendingMetadataFadeIn = false;
		SetMetadataAlpha(0.0f);
		UpdateTickEnabled();
		return;
	}

	MetadataFadeStartAlpha = MetadataAlpha;
	MetadataFadeTargetAlpha = bFadeIn ? 1.0f : 0.0f;
	MetadataFadeElapsed = 0.0f;
	bMetadataFading = !FMath::IsNearlyEqual(MetadataFadeStartAlpha, MetadataFadeTargetAlpha, KINDA_SMALL_NUMBER);
	if (!bMetadataFading)
	{
		SetMetadataAlpha(MetadataFadeTargetAlpha);
	}
	UpdateTickEnabled();
}

void AMemoryPhotoActor::UpdateTickEnabled()
{
	SetActorTickEnabled(bThrowFlying || bAnimating || bHoverFollowing || bMetadataFading || ShouldIdleDrift() || FMemoryPhotoPrintMotionState::WantsTick(*this));
}

bool AMemoryPhotoActor::ShouldIdleDrift() const
{
	// Only visible, settled photos drift. Anything mid-animation, held, or opened is being
	// driven deliberately and must not be nudged.
	return bEnableIdleDrift
		&& !bExpanded
		&& !bHovered
		&& !bAnimating
		&& !bHoverFollowing
		&& !IsHidden()
		&& bHasStoredOriginalTransform
		&& !FMemoryPhotoPrintMotionState::BlocksIdleDrift(*this);
}

void AMemoryPhotoActor::ApplyIdleDrift()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Time = World->GetTimeSeconds();

	// Hash the index into a phase so neighbouring photos never sway in unison.
	uint32 Hash = static_cast<uint32>(AssignedPhotoIndex + 1) * 2654435761u;
	Hash ^= Hash >> 15;
	Hash *= 2246822519u;
	Hash ^= Hash >> 13;
	const float Phase = static_cast<float>(Hash & 0x0000FFFFu) / static_cast<float>(0x0000FFFFu) * TWO_PI;

	const float Speed = FMath::Max(IdleDriftSpeed, 0.0f);
	const float Amplitude = FMath::Max(IdleDriftAmplitudeCm, 0.0f);

	// Three slightly different rates keep the path from looking like a simple circle.
	const float SwayUp = FMath::Sin(Time * Speed + Phase) * Amplitude;
	const float SwaySide = FMath::Sin(Time * Speed * 0.77f + Phase * 1.7f) * Amplitude * 0.6f;
	const float SwayYaw = FMath::Sin(Time * Speed * 0.61f + Phase * 0.9f) * IdleDriftRotationDegrees;

	FTransform DriftedTransform = LayoutTransform;
	// Offset along the photo's own axes so the sway reads the same wherever it sits on the helix.
	const FVector LocalOffset(SwaySide, 0.0f, SwayUp);
	DriftedTransform.SetLocation(LayoutTransform.GetLocation() + LayoutTransform.TransformVector(LocalOffset));
	DriftedTransform.SetRotation((LayoutTransform.GetRotation().Rotator() + FRotator(0.0f, SwayYaw, 0.0f)).Quaternion());

	SetActorTransform(DriftedTransform, false, nullptr, ETeleportType::TeleportPhysics);
}

bool AMemoryPhotoActor::MaterialHasScalarParameter(FName ParameterName) const
{
	if (!DynamicMaterial || ParameterName.IsNone())
	{
		return false;
	}

	float Value = 0.0f;
	return DynamicMaterial->GetScalarParameterValue(ParameterName, Value);
}

// ---- The print API (overnight T7) ----
// With mr.Print.Enabled 0 (or no paper) every call falls through to the old behaviour.

void AMemoryPhotoActor::SetPrintFace(EMemoryRoomPrintFace Face, bool bAnimate)
{
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (!State || Face == EMemoryRoomPrintFace::Flipping)
	{
		return;
	}

	const bool bFaceUp = Face == EMemoryRoomPrintFace::Front;
	if (!bFaceUp)
	{
		// Turned down on purpose (a cover): a self-flip that was waiting no longer applies.
		State->PendingAutoFlipAt = -1.0;
	}

	if (!bAnimate)
	{
		State->Flip.SetFace(bFaceUp);
		PrintFace = Face;
		State->bBackShowing = !bFaceUp;
		FMemoryPhotoPrintMotionState::MRRevealFix_SyncPhotoMesh(*this, *State);
		State->DisplayAngle = bFaceUp ? 0.0f : 180.0f;
		if (bFaceUp && State->bLayoutPending)
		{
			FMemoryPhotoPrintMotionState::LayoutPaper(*this, true);
		}
		else
		{
			FMemoryPhotoPrintMotionState::ApplyFlipAngle(*this, *State, State->DisplayAngle, true);
		}
		FMemoryPhotoPrintMotionState::UpdateBackText(*this);
		UpdateTickEnabled();
		return;
	}

	State->Flip.StartFlip(bFaceUp);
	if (!State->Flip.IsFlipping())
	{
		// Already resting on that face.
		PrintFace = Face;
		return;
	}
	PrintFace = EMemoryRoomPrintFace::Flipping;
	FMemoryPhotoPrintMotionState::UpdateBackText(*this);
	UpdateTickEnabled();
}

bool AMemoryPhotoActor::IsFaceDown() const
{
	const FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	return State && State->bBackShowing;
}

void AMemoryPhotoActor::SetHome(const FMemoryRoomPhotoHome& Home)
{
	PrintHome = Home;
	if (FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this))
	{
		State->bHomeSet = true;
		if (State->Flight.IsActive())
		{
			State->Flight.SetHome(Home.HomeWorld);
		}
	}
}

void AMemoryPhotoActor::BeginHeld(EMemoryRoomHand Hand)
{
	CancelThrowView();
	PrintHeldHand = Hand;
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (!State)
	{
		PrintState = EMemoryRoomPrintState::Held;
		return;
	}

	// Remember home before the hand moves the actor.
	EnsureOriginalTransformStored();
	FMemoryPhotoPrintMotionState::StopMotion(*this, *State);
	if (bPrintHanging)
	{
		State->HangPose = FMRPrintHangPose();
		State->Sway.ResetSwing();
		State->bHangAwake = false;
	}
	bHovered = false;
	UpdateHoverFeedback();
	bAnimating = false;
	bHoverFollowing = false;

	PrintState = EMemoryRoomPrintState::Held;
	State->HeldScale = GetActorScale3D();
	State->Follower.Reset(GetActorTransform());
	FMemoryPhotoPrintMotionState::UpdateBackText(*this);
	UpdateTickEnabled();
}

void AMemoryPhotoActor::SetHeldTarget(const FTransform& GripWorld, float Dt)
{
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (!State)
	{
		// Old behaviour: the photo sits rigidly on the grip.
		if (PrintState == EMemoryRoomPrintState::Held)
		{
			SetActorLocationAndRotation(GripWorld.GetLocation(), GripWorld.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
		return;
	}
	if (PrintState != EMemoryRoomPrintState::Held)
	{
		return;
	}

	const FTransform Target = FMemoryPhotoPrintMotionState::MakeHeldTarget(*this, *State, GripWorld);
	FVector Eye = Target.GetLocation(); // no camera => no eye tilt
	FMemoryPhotoPrintMotionState::GetCameraLocation(*this, Eye);
	SetActorTransform(State->Follower.Step(Dt, Target, Eye), false, nullptr, ETeleportType::TeleportPhysics);
	FMemoryPhotoPrintMotionState::SetFlexAmount(*this, *State, State->Follower.GetFlexAmount());
}

void AMemoryPhotoActor::EndHeld(EMemoryRoomReleaseKind Kind, FVector VelocityCmS)
{
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (!State)
	{
		PrintState = EMemoryRoomPrintState::Home;
		if (Kind == EMemoryRoomReleaseKind::ThrowEnlarge && ThrowToView(VelocityCmS))
		{
			return;
		}
		if (Kind != EMemoryRoomReleaseKind::PlaceInSpace)
		{
			StartReturnHome();
		}
		return;
	}
	if (PrintState != EMemoryRoomPrintState::Held)
	{
		return;
	}
	FMemoryPhotoPrintMotionState::SetFlexAmount(*this, *State, 0.0f);
	if (Kind == EMemoryRoomReleaseKind::ThrowEnlarge && !ThrowToView(VelocityCmS))
	{
		// No camera to throw toward: today's let-go.
		Kind = EMemoryRoomReleaseKind::LetGo;
	}

	switch (Kind)
	{
	case EMemoryRoomReleaseKind::PlaceInSpace:
		PrintState = EMemoryRoomPrintState::Placed;
		StartSettle();
		break;
	case EMemoryRoomReleaseKind::ThrowEnlarge:
		// ThrowToView set Enlarged and started the flight to the viewing spot.
		break;
	case EMemoryRoomReleaseKind::PullBack:
	case EMemoryRoomReleaseKind::Cancel:
		StartReturnHome();
		break;
	default:
		// LetGo / Auto: it stays where it was let go for the grace, then flies home.
		PrintState = EMemoryRoomPrintState::Returning;
		State->GraceRemaining = FMath::Max(LetGoGraceSeconds, 0.0f);
		if (State->GraceRemaining <= 0.0f)
		{
			StartReturnHome();
		}
		break;
	}
	FMemoryPhotoPrintMotionState::UpdateBackText(*this);
	UpdateTickEnabled();
}

void AMemoryPhotoActor::StartReturnHome()
{
	// Going home by any path (album, collapse, cancel) ends viewing; a throw flight would fight the return.
	ClearThrowViewState();
	bTakenFromView = false;
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (!State)
	{
		// Old release: straight back to the layout.
		PrintState = EMemoryRoomPrintState::Home;
		if (bExpanded)
		{
			Collapse();
		}
		else if (bHasStoredOriginalTransform)
		{
			SetActorTransform(LayoutTransform, false, nullptr, ETeleportType::TeleportPhysics);
		}
		return;
	}

	EnsureOriginalTransformStored();
	FMemoryPhotoPrintMotionState::StopMotion(*this, *State);
	if (bExpanded)
	{
		bExpanded = false;
		bPendingCollapse = false;
		bPendingMetadataFadeIn = false;
		StartMetadataFade(false);
	}
	bHovered = false;
	UpdateHoverFeedback();
	bAnimating = false;
	bHoverFollowing = false;

	PrintState = EMemoryRoomPrintState::Returning;
	State->Flight.Start(GetActorTransform(), FMemoryPhotoPrintMotionState::HomeTarget(*this, *State));
	FMemoryPhotoPrintMotionState::UpdateBackText(*this);
	UpdateTickEnabled();
}

void AMemoryPhotoActor::StartSettle()
{
	if (!bThrowFlying)
	{
		ClearThrowViewState();
	}
	bTakenFromView = false;
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (!State)
	{
		return;
	}
	FMemoryPhotoPrintMotionState::ApplyConfigs(*this, *State);
	const FTransform Here = GetActorTransform();
	State->Settle.Start(Here, Here);
	UpdateTickEnabled();
}

namespace
{
	// The one photo thrown to view at a time.
	TWeakObjectPtr<AMemoryPhotoActor> MRThrowView_CurrentPhoto;
}

bool AMemoryPhotoActor::ThrowToView(const FVector& ReleaseVelocityCmS)
{
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	if (!Controller || !Controller->PlayerCameraManager)
	{
		return false;
	}
	const FVector Head = Controller->PlayerCameraManager->GetCameraLocation();
	const FVector HeadForward = Controller->PlayerCameraManager->GetCameraRotation().Vector();

	if (AMemoryPhotoActor* Previous = MRThrowView_CurrentPhoto.Get())
	{
		if (Previous != this && Previous->bThrownToView)
		{
			Previous->SendThrownHome();
		}
	}

	// The sheet in actor-local space. Without the print, the picture faces the actor's +X, upright along +Z.
	FVector FrontLocal = FVector::XAxisVector;
	FVector UpLocal = FVector::ZAxisVector;
	FVector CentreLocal = FVector::ZeroVector;
	float SheetWidth = GetDisplayWidth();
	float SheetHeight = GetDisplayHeight();
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (State)
	{
		FMemoryPhotoPrintMotionState::StopMotion(*this, *State);
		FrontLocal = State->NormalAxis;
		UpLocal = State->UpAxis;
		CentreLocal = State->SheetCentre;
		SheetWidth = State->SheetWidth;
		SheetHeight = State->SheetHeight;
	}

	const FMRThrowViewConfig Config;
	const float Aspect = SheetHeight > KINDA_SMALL_NUMBER ? SheetWidth / SheetHeight : 1.0f;
	const FMRThrowViewTarget View = MemoryRoomThrowView::ComputeViewTarget(Head, HeadForward, GetActorLocation(), ReleaseVelocityCmS, Aspect, Config);
	const float Scale = MemoryRoomThrowView::ScaleForSheetWidth(SheetWidth, Config);
	const FQuat Rotation = View.Rotation * FRotationMatrix::MakeFromXZ(FrontLocal, UpLocal).ToQuat().Inverse();
	const FVector Location = View.Location - Rotation.RotateVector(CentreLocal * Scale);

	bAnimating = false;
	bHoverFollowing = false;
	bHovered = false;
	UpdateHoverFeedback();
	PrintState = EMemoryRoomPrintState::Enlarged;
	// A controller grab holds the photo expanded at OriginalTransform x GrabScaleMultiplier; a re-grab
	// applies that multiplier again, so it must start from the normal (unexpanded) size, not the held one.
	ThrowRestoreScale = (bExpanded && bHasStoredOriginalTransform) ? OriginalTransform.GetScale3D() : GetActorScale3D();
	bTakenFromView = false;
	ThrowFlightStart = GetActorTransform();
	ThrowFlightTarget = FTransform(Rotation, Location, FVector(Scale));
	ThrowFlightVelocityCmS = ReleaseVelocityCmS;
	ThrowFlightElapsed = 0.0f;
	bThrowFlying = true;
	bThrownToView = true;
	MRThrowView_CurrentPhoto = this;
	FMemoryPhotoPrintMotionState::PlayFeedback(*this, EMemoryRoomFeedback::PhotoThrowEnlarge);
	UpdateTickEnabled();
	return true;
}

void AMemoryPhotoActor::StepThrowFlight(float DeltaTime)
{
	const FMRThrowViewConfig Config;
	ThrowFlightElapsed += FMath::Max(DeltaTime, 0.0f);
	const float Alpha = FMath::Clamp(ThrowFlightElapsed / FMath::Max(Config.FlightSeconds, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
	if (Alpha >= 1.0f)
	{
		bThrowFlying = false;
		SetActorTransform(ThrowFlightTarget, false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}
	const float Eased = MemoryRoomThrowView::EaseOut(Alpha);
	const FVector Location = MemoryRoomThrowView::EvaluateFlightLocation(
		ThrowFlightStart.GetLocation(), ThrowFlightTarget.GetLocation(), ThrowFlightVelocityCmS, Alpha, Config);
	const FQuat Rotation = FQuat::Slerp(ThrowFlightStart.GetRotation(), ThrowFlightTarget.GetRotation(), Eased);
	const FVector Scale = FMath::Lerp(ThrowFlightStart.GetScale3D(), ThrowFlightTarget.GetScale3D(), Eased);
	SetActorTransform(FTransform(Rotation, Location, Scale), false, nullptr, ETeleportType::TeleportPhysics);
}

void AMemoryPhotoActor::CancelThrowView()
{
	if (!bThrownToView && !bThrowFlying)
	{
		return;
	}
	ClearThrowViewState();
	// In the hand again: its next gentle release goes home (see WasTakenFromView).
	bTakenFromView = true;
	SetActorScale3D(ThrowRestoreScale);
	if (PrintState == EMemoryRoomPrintState::Enlarged)
	{
		PrintState = EMemoryRoomPrintState::Home;
	}
	UpdateTickEnabled();
}

void AMemoryPhotoActor::ClearThrowViewState()
{
	bThrowFlying = false;
	bThrownToView = false;
	if (MRThrowView_CurrentPhoto.Get() == this)
	{
		MRThrowView_CurrentPhoto.Reset();
	}
}

void AMemoryPhotoActor::SendThrownHome()
{
	ClearThrowViewState();
	// The return flight blends from the big print to its home transform (home scale included).
	StartReturnHome();
	UpdateTickEnabled();
}

void AMemoryPhotoActor::SetHangPivot(bool bHanging, float SwayScale)
{
	bPrintHanging = bHanging;
	PrintSwayScale = FMath::Max(SwayScale, 0.0f);
	FMemoryPhotoPrintMotionState* State = FMemoryPhotoPrintMotionState::Active(*this);
	if (!State)
	{
		return;
	}

	const bool bFree = !FMemoryPhotoPrintMotionState::OwnsTransform(*this) && !bExpanded && !bHovered && !bAnimating && !bHoverFollowing;
	if (!bHanging)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(State->GustTimer);
		}
		State->HangPose = FMRPrintHangPose();
		State->Sway.ResetSwing();
		State->bHangAwake = false;
		if (bFree && bHasStoredOriginalTransform)
		{
			SetActorTransform(LayoutTransform, false, nullptr, ETeleportType::TeleportPhysics);
		}
		UpdateTickEnabled();
		return;
	}

	if (!State->bSwayInitialized || State->SwaySeed != AssignedPhotoIndex)
	{
		State->Sway.Init(AssignedPhotoIndex * 7919 + 17);
		State->SwaySeed = AssignedPhotoIndex;
		State->bSwayInitialized = true;
		FMemoryPhotoPrintMotionState::ApplyConfigs(*this, *State);
	}
	// Distance along the line: arc length around the world origin (the player's spawn, which the
	// clothesline crescent is built around), so the gust phase runs from one end to the other.
	EnsureOriginalTransformStored();
	const FVector Where = LayoutTransform.GetLocation();
	State->AlongLineCm = static_cast<float>(FVector2D(Where.X, Where.Y).Size() * FMath::Atan2(Where.Y, Where.X));

	// Idle drift stops for hanging prints: bring the print back to plumb.
	if (bFree && bHasStoredOriginalTransform && FMemoryPhotoPrintMotionState::HangPoseIsZero(*State))
	{
		SetActorTransform(LayoutTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
	FMemoryPhotoPrintMotionState::ScheduleGust(*this, FMemoryPhotoPrintMotionState::GetNow(*this));
	UpdateTickEnabled();
}

void AMemoryPhotoActor::SetPrintBorderOverrideCm(float TopAndSidesCm, float BottomCm)
{
	PrintBorderOverrideCm = TopAndSidesCm >= 0.0f ? TopAndSidesCm : -1.0f;
	PrintBorderBottomOverrideCm = BottomCm >= 0.0f ? BottomCm : -1.0f;
	FMemoryPhotoPrintMotionState::LayoutPaper(*this, false);
}

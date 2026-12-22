/************************************************************************************
 * Strategic-map loading layout for source-faithful, aspect-correct map transitions.
 ************************************************************************************/

#include "SStrategicMapLayout.h"
#include "SLoadingScreenText.h"

#include "AsyncLoadingScreenLibrary.h"
#include "Engine/Texture2D.h"
#include "Slate/DeferredCleanupSlateBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "LoadingScreenSettings.h"

#define LOCTEXT_NAMESPACE "StrategicMapLoadingScreen"

namespace StrategicMapLoadingScreen
{
	struct FPlacedBackground
	{
		FVector2D DisplaySize = FVector2D::ZeroVector;
		FVector2D Origin = FVector2D::ZeroVector;
		FSlateRect GameRect = FSlateRect(0.0f, 0.0f, 0.0f, 0.0f);
	};

	FPlacedBackground PlaceBackground(
		const FVector2D& ViewSize,
		const FVector2D& SourceSize,
		const FVector4& SourceGameRect,
		const bool bAnchorToRight)
	{
		FPlacedBackground Result;
		if (ViewSize.X <= 0.0f || ViewSize.Y <= 0.0f || SourceSize.X <= 0.0f || SourceSize.Y <= 0.0f)
		{
			return Result;
		}

		const float GameWidthPixels = static_cast<float>(SourceGameRect.Z);
		const float GameHeightPixels = static_cast<float>(SourceGameRect.W);
		if (GameWidthPixels <= 0.0f || GameHeightPixels <= 0.0f)
		{
			return Result;
		}

		// The gameplay rectangle is the protected coordinate frame. A single uniform
		// scale keeps all of it visible; only the surrounding source buffer may crop.
		const float Scale = GetDefault<UAsyncLoadingScreenLibrary>()->GetStrategicMapDisplayScale(ViewSize, SourceSize, SourceGameRect, bAnchorToRight);
		 Result.DisplaySize = SourceSize * Scale;
		 Result.Origin = FVector2D(bAnchorToRight ? ViewSize.X - Result.DisplaySize.X : 0.0f, (ViewSize.Y - Result.DisplaySize.Y) * 0.5f);
		 const FVector2D GameOrigin = Result.Origin + FVector2D(SourceGameRect.X, SourceGameRect.Y) * Scale;
		 Result.GameRect = FSlateRect(GameOrigin.X, GameOrigin.Y, GameOrigin.X + GameWidthPixels * Scale, GameOrigin.Y + GameHeightPixels * Scale);
		 return Result;
	}

	class SStrategicMapBackdrop final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SStrategicMapBackdrop) {}
			SLATE_ARGUMENT(UTexture2D*, Background)
			SLATE_ARGUMENT(FVector2D, BackgroundPixelSize)
			SLATE_ARGUMENT(FVector4, GameViewportRectPixels)
			SLATE_ARGUMENT(bool, AnchorBackgroundToRight)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			BackgroundPixelSize = InArgs._BackgroundPixelSize;
			GameViewportRectPixels = InArgs._GameViewportRectPixels;
			bAnchorBackgroundToRight = InArgs._AnchorBackgroundToRight;
			if (IsValid(InArgs._Background))
			{
				BackgroundBrush = FDeferredCleanupSlateBrush::CreateBrush(InArgs._Background);
			}
		}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return BackgroundPixelSize;
		}

		virtual int32 OnPaint(
			const FPaintArgs& Args,
			const FGeometry& AllottedGeometry,
			const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements,
			int32 LayerId,
			const FWidgetStyle& InWidgetStyle,
			bool bParentEnabled) const override
		{
			const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FVector2D ViewSize = AllottedGeometry.GetLocalSize();
			const FPlacedBackground Placement = PlaceBackground(
				ViewSize,
				BackgroundPixelSize,
				GameViewportRectPixels,
				bAnchorBackgroundToRight);

			FSlateDrawElement::MakeBox(
				OutDrawElements,
				LayerId,
				AllottedGeometry.ToPaintGeometry(),
				WhiteBrush,
				ESlateDrawEffect::None,
				FLinearColor::Black);

			if (BackgroundBrush.IsValid())
			{
				FSlateDrawElement::MakeBox(
					OutDrawElements,
					LayerId + 1,
					AllottedGeometry.ToPaintGeometry(
						FVector2f(Placement.DisplaySize),
						FSlateLayoutTransform(FVector2f(Placement.Origin))),
					BackgroundBrush->GetSlateBrush(),
					ESlateDrawEffect::None,
					FLinearColor::White);
			}

			const float GameWidth = Placement.GameRect.Right - Placement.GameRect.Left;
						const float Thickness = 120.0f * GameWidth / GameViewportRectPixels.Z;
						const FLinearColor FrameColor = FLinearColor::White;
			
						auto DrawFramePart = [&](const float X, const float Y, const float Width, const float Height, const bool bFog = false)
						{
							if (Width <= 0.0f || Height <= 0.0f)
							{
								return;
							}
							FSlateDrawElement::MakeBox(
								OutDrawElements,
								LayerId + 2,
								AllottedGeometry.ToPaintGeometry(
									FVector2f(Width, Height),
									FSlateLayoutTransform(FVector2f(X, Y))),
								WhiteBrush,
								ESlateDrawEffect::None,
								bFog ? FLinearColor(0.0f, 0.0f, 0.0f, 0.70f) : FrameColor);
						};
						DrawFramePart(0.0f, 0.0f, FMath::Max(0.0f, Placement.GameRect.Left - Thickness), ViewSize.Y, true);
						DrawFramePart(Placement.GameRect.Right + Thickness, 0.0f, FMath::Max(0.0f, ViewSize.X - Placement.GameRect.Right - Thickness), ViewSize.Y, true);

			// Four strips sit strictly outside the 4096x4096 gameplay rectangle.
			DrawFramePart(
				Placement.GameRect.Left - Thickness,
				Placement.GameRect.Top - Thickness,
				GameWidth + Thickness * 2.0f,
				Thickness);
			DrawFramePart(
				Placement.GameRect.Left - Thickness,
				Placement.GameRect.Bottom,
				GameWidth + Thickness * 2.0f,
				Thickness);
			DrawFramePart(
				Placement.GameRect.Left - Thickness,
				Placement.GameRect.Top,
				Thickness,
				Placement.GameRect.Bottom - Placement.GameRect.Top);
			DrawFramePart(
				Placement.GameRect.Right,
				Placement.GameRect.Top,
				Thickness,
				Placement.GameRect.Bottom - Placement.GameRect.Top);

			return LayerId + 2;
		}

	private:
		TSharedPtr<FDeferredCleanupSlateBrush> BackgroundBrush;
		FVector2D BackgroundPixelSize = FVector2D(7680.0f, 4320.0f);
		FVector4 GameViewportRectPixels = FVector4(0.0, 0.0, 4096.0, 4096.0);
		bool bAnchorBackgroundToRight = false;
	};

	TSharedRef<SWidget> MakePrimaryPanel(
		const FStrategicMapLoadingScreenData& Data,
		const TAttribute<float>& DpiScale)
	{
		const FLinearColor Brass(0.80f, 0.63f, 0.22f, 1.0f);
		TSharedRef<SVerticalBox> Content = SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 6.0f)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("BriefingKicker", "OPERATIONAL BRIEFING / 战役简报"))
				.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
				.ColorAndOpacity(Brass)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 12.0f)
			[
				SNew(STextBlock)
				.Text(Data.PrimaryTitle)
				.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(true))
				.ColorAndOpacity(FLinearColor(0.93f, 0.88f, 0.73f, 1.0f))
				.AutoWrapText(true)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SSeparator)
				.Thickness(1.0f)
				.ColorAndOpacity(FLinearColor(0.38f, 0.32f, 0.18f, 0.8f))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 14.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock)
				.Text(Data.PrimaryBody)
				.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
				.ColorAndOpacity(FLinearColor(0.76f, 0.78f, 0.70f, 1.0f))
				.AutoWrapText(true)
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SSpacer)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 12.0f, 0.0f, 5.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([]
					{
						return UAsyncLoadingScreenLibrary::GetLoadingStageText();
					})
					.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
					.ColorAndOpacity(FLinearColor(0.88f, 0.81f, 0.58f, 1.0f))
					.AutoWrapText(true)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(12.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([]
					{
						const float Progress = UAsyncLoadingScreenLibrary::GetEstimatedLoadingProgress();
						return Progress > 0.0f ? FText::AsPercent(Progress) : FText::GetEmpty();
					})
					.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
					.ColorAndOpacity(FLinearColor(0.88f, 0.81f, 0.58f, 1.0f))
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(STextBlock)
				.Text_Lambda([]
				{
					return UAsyncLoadingScreenLibrary::GetLoadingDetailText();
				})
				.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
				.ColorAndOpacity(FLinearColor(0.65f, 0.69f, 0.64f, 1.0f))
				.AutoWrapText(true)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 12.0f)
			[
				SNew(SProgressBar)
				.Percent_Lambda([]
				{
					const float Progress = UAsyncLoadingScreenLibrary::GetEstimatedLoadingProgress();
					return Progress > 0.0f ? TOptional<float>(Progress) : TOptional<float>();
				})
				.FillColorAndOpacity(Brass)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 14.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SCircularThrobber)
					.NumPieces(6)
					.Period(0.75f)
					.Radius(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false).Size * 1.5f)
					.ColorAndOpacity(Brass)
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				.Padding(12.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("LoadingBattlefield", "正在进入战场  /  LOADING THEATER"))
					.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
					.ColorAndOpacity(FLinearColor(0.88f, 0.81f, 0.58f, 1.0f))
				]
			];
		
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor::Transparent)
			.Padding(18.0f)
			[
				SNew(SSafeZone)
				.IsTitleSafe(true)
				[
					SNew(SDPIScaler)
					.DPIScale(1.0f)
					[
						SNew(SScrollBox)
						+ SScrollBox::Slot()
						[
							Content
						]
					]
				]
			];
	}

	TSharedRef<SWidget> MakeSecondaryPanel(
		const FStrategicMapLoadingScreenData& Data,
		const TAttribute<float>& DpiScale)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor::Transparent)
			.Padding(14.0f)
			[
				SNew(SSafeZone)
				.IsTitleSafe(true)
				[
					SNew(SDPIScaler)
					.DPIScale(1.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("TimelineKicker", "THEATER CLOCK / 战区时序"))
							.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
							.ColorAndOpacity(FLinearColor(0.80f, 0.63f, 0.22f, 1.0f))
							.AutoWrapText(true)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 8.0f, 0.0f, 14.0f)
						[
							SNew(STextBlock)
							.Text(Data.SecondaryTitle)
							.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(true))
							.ColorAndOpacity(FLinearColor(0.90f, 0.86f, 0.72f, 1.0f))
							.AutoWrapText(true)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(Data.SecondaryBody)
							.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
							.ColorAndOpacity(FLinearColor(0.67f, 0.73f, 0.69f, 1.0f))
							.AutoWrapText(true)
						]
						+ SVerticalBox::Slot()
						.FillHeight(1.0f)
						[
							SNew(SSpacer)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(LOCTEXT("DirectBounds", "DIRECT BOUNDS\n4096 × 4096"))
							.Font(GetDefault<ULoadingScreenSettings>()->GetReadableFont(false))
							.ColorAndOpacity(FLinearColor(0.56f, 0.50f, 0.31f, 1.0f))
							.AutoWrapText(true)
						]
					]
				]
			];
	}
}

void SStrategicMapLayout::Construct(const FArguments& InArgs, const FALoadingScreenSettings& Settings)
{
	class SHistoryRouteOverlay final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SHistoryRouteOverlay) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const FVector2D& InSourceSize, const FVector4& InGameRect,
			bool bInAnchorToRight, bool bInEurope)
		{
			SourceSize = InSourceSize;
			GameRect = InGameRect;
			bAnchorToRight = bInAnchorToRight;
			bEurope = bInEurope;
			const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
			Font = Settings->GetReadableFont(false);
			HeadingFont = Settings->GetReadableFont(true);
			bPreparedText = LoadingScreenText::NeedsPreparation();
			if (bPreparedText)
			{
				const float WrapWidth = Font.Size * 16.0f;
				for (const FPhase& Phase : GetPhases(bEurope))
				{
					if (!Phase.EventName.IsEmpty())
					{
						FEventLabels& Labels = EventLabels.Add(&Phase);
						Labels.PreparedTitle = LoadingScreenText::Prepare(Phase.EventName, HeadingFont, WrapWidth);
						Labels.PreparedDetail = LoadingScreenText::Prepare(Phase.EventDetail, Font, WrapWidth);
					}
				}
			}
			ForceVolatile(true);
		}

		FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return FVector2D::ZeroVector;
		}

		int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
			const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
			int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const StrategicMapLoadingScreen::FPlacedBackground Placement = StrategicMapLoadingScreen::PlaceBackground(
				AllottedGeometry.GetLocalSize(), SourceSize, GameRect, bAnchorToRight);
			const float Scale = static_cast<float>(Placement.DisplaySize.X / 1920.0);
			if (Scale <= 0.0f)
			{
				return LayerId;
			}

			const FPaintGeometry BackgroundGeometry = AllottedGeometry.ToPaintGeometry(
				FVector2f(Placement.DisplaySize), FSlateLayoutTransform(FVector2f(Placement.Origin)));
			const FSlateRenderTransform& Transform = BackgroundGeometry.GetAccumulatedRenderTransform();
			const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
			const FSlateResourceHandle& SolidBrush = WhiteBrush->GetRenderingResource();
			const double Now = FPlatformTime::Seconds();
			if (PlaybackStartedAt == 0.0)
			{
				PlaybackStartedAt = Now;
			}
			const float Seconds = static_cast<float>(Now - PlaybackStartedAt);

			const TArray<FPhase>& Phases = GetPhases(bEurope);
			const FPhase& Surrender = Phases.Last();
			const bool bSurrendered = Seconds >= Surrender.Start;
			const float ControlOpacity = 1.0f - FMath::SmoothStep(Surrender.Start, Surrender.Start + 0.72f, Seconds);

			TArray<FSlateVertex> OccupiedVertices;
			TArray<SlateIndex> OccupiedIndices;
			TArray<FSlateVertex> SymbolVertices;
			TArray<SlateIndex> SymbolIndices;
			for (const FArea& Area : GetStartingControl(bEurope))
			{
				DrawTerritory(Area, 1.22f, Seconds, ControlOpacity, Transform, Scale, OccupiedVertices, OccupiedIndices);
			}

			for (const FPhase& Phase : Phases)
			{
				const float Age = Seconds - Phase.Start;
				if (Age < 0.0f)
				{
					break;
				}
				if (Age < 3.0f && (!bSurrendered || &Phase == &Surrender))
				{
					DrawEvent(Phase, Age, Scale, AllottedGeometry, Args, MyCullingRect, Placement, WhiteBrush, OutDrawElements, LayerId + 4);
				}
				if (Age >= Phase.AreaStart)
				{
					const float Reveal = Phase.AreaStart == 0.0f
						? 1.22f
						: 1.22f * FMath::SmoothStep(Phase.AreaStart, Phase.OccupiedAt + 0.26f, Age);
					for (const FArea& Area : Phase.Areas)
					{
						DrawTerritory(Area, Reveal, Seconds, ControlOpacity, Transform, Scale, OccupiedVertices, OccupiedIndices);
					}
				}

				for (const FRoute& Route : Phase.Routes)
				{
					DrawRoute(Route, Age, Scale, FLinearColor(Phase.Color), BackgroundGeometry, OutDrawElements,
						LayerId + 1, SymbolVertices, SymbolIndices);
				}
				const float MarkerOpacity = FMath::Lerp(1.0f, 0.74f, FMath::SmoothStep(0.35f, 1.25f, Age));
				for (const FVector2f& Marker : Phase.Markers)
				{
					DrawCity(Marker * Scale, Scale, MarkerOpacity, Transform, SymbolVertices, SymbolIndices);
				}
			}

			if (!OccupiedIndices.IsEmpty())
			{
				FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, SolidBrush,
					OccupiedVertices, OccupiedIndices, nullptr, 0, 0);
			}
			if (!SymbolIndices.IsEmpty())
			{
				FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId + 3, SolidBrush,
					SymbolVertices, SymbolIndices, nullptr, 0, 0);
			}

			DrawMonth(FMath::Min(Seconds, Surrender.Start), AllottedGeometry, Placement.GameRect, WhiteBrush, OutDrawElements, LayerId + 8);
			return LayerId + 9;
		}

	private:
		struct FHistoryPoint
		{
			FVector2f Position;
			float PositionOnTimeline;
		};

		struct FRoute
		{
			float Delay;
			float Duration;
			TArray<FHistoryPoint> Points;
		};

		struct FArea
		{
			TArray<FHistoryPoint> Boundary;
			TArray<SlateIndex> Triangles;
			float WithdrawAt = 0.0f;
		};

		struct FPhase
		{
			float Start;
			float AreaStart;
			float OccupiedAt;
			FText EventDate;
			FText EventName;
			FText EventDetail;
			FColor Color;
			TArray<FRoute> Routes;
			TArray<FArea> Areas;
			TArray<FVector2f> Markers;
		};

		struct FEventLabels
		{
			LoadingScreenText::FPreparedTextPtr PreparedTitle;
			LoadingScreenText::FPreparedTextPtr PreparedDetail;
			TSharedPtr<STextBlock> Title;
			TSharedPtr<STextBlock> Detail;
			float WrapWidth = 0.0f;
		};

		static void DrawTerritory(const FArea& Area, float Reveal, float Seconds, float ControlOpacity,
			const FSlateRenderTransform& Transform, float Scale,
			TArray<FSlateVertex>& Vertices, TArray<SlateIndex>& Indices)
		{
			if (Area.WithdrawAt > 0.0f)
			{
				ControlOpacity *= 1.0f - FMath::SmoothStep(Area.WithdrawAt, Area.WithdrawAt + 1.0f, Seconds);
			}
			if (ControlOpacity <= 0.0f)
			{
				return;
			}

			const int32 FirstVertex = Vertices.Num();
			for (const FHistoryPoint& Point : Area.Boundary)
			{
				const float Opacity = FMath::SmoothStep(0.0f, 0.22f, Reveal - Point.PositionOnTimeline);
				const FColor Ink(28, 21, 14, static_cast<uint8>(188.0f * ControlOpacity * Opacity));
				Vertices.Add(FSlateVertex::Make(Transform, Point.Position * Scale, FVector2f::ZeroVector, Ink));
			}
			for (SlateIndex Index : Area.Triangles)
			{
				Indices.Add(static_cast<SlateIndex>(FirstVertex + Index));
			}
		}

		static void DrawCity(FVector2f Position, float Scale, float Opacity, const FSlateRenderTransform& Transform,
			TArray<FSlateVertex>& Vertices, TArray<SlateIndex>& Indices)
		{
			static const FVector2f Circle[] =
			{
				{1.0f, 0.0f}, {0.71f, 0.71f}, {0.0f, 1.0f}, {-0.71f, 0.71f},
				{-1.0f, 0.0f}, {-0.71f, -0.71f}, {0.0f, -1.0f}, {0.71f, -0.71f}
			};
			const auto AddDisc = [&](float Radius, FColor Color)
			{
				const int32 FirstVertex = Vertices.Num();
				Vertices.Add(FSlateVertex::Make(Transform, Position, FVector2f::ZeroVector, Color));
				for (const FVector2f& Unit : Circle)
				{
					Vertices.Add(FSlateVertex::Make(Transform, Position + Unit * Radius, FVector2f::ZeroVector, Color));
				}
				for (int32 Index = 0; Index < UE_ARRAY_COUNT(Circle); ++Index)
				{
					Indices.Add(static_cast<SlateIndex>(FirstVertex));
					Indices.Add(static_cast<SlateIndex>(FirstVertex + 1 + Index));
					Indices.Add(static_cast<SlateIndex>(FirstVertex + 1 + (Index + 1) % UE_ARRAY_COUNT(Circle)));
				}
			};
			AddDisc(FMath::Max(3.8f, 4.6f * Scale), FColor(243, 217, 172, static_cast<uint8>(82.0f * Opacity)));
			AddDisc(FMath::Max(1.8f, 2.2f * Scale), FColor(255, 242, 210, static_cast<uint8>(243.0f * Opacity)));
		}

		static void DrawRoute(const FRoute& Route, float Age, float Scale, FLinearColor Tint,
			const FPaintGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
			TArray<FSlateVertex>& HeadVertices, TArray<SlateIndex>& HeadIndices)
		{
			const float RouteTime = Age - Route.Delay;
			const float Progress = FMath::SmoothStep(0.0f, Route.Duration, RouteTime);
			Tint.A = 1.0f - FMath::SmoothStep(Route.Duration, Route.Duration + 0.39f, RouteTime);
			const float Distance = Route.Points.Last().PositionOnTimeline * Progress;
			if (Tint.A <= 0.0f || Distance * Scale < 0.75f)
			{
				return;
			}

			const float HeadLength = FMath::Min(12.0f, Distance * 0.60f);
			const float StemDistance = Distance - HeadLength * 0.82f;
			TArray<FVector2f> Stem;
			Stem.Reserve(Route.Points.Num());
			Stem.Add(Route.Points[0].Position * Scale);
			FVector2f Tip = Stem[0];
			bool bStemFinished = false;
			for (int32 Index = 1; Index < Route.Points.Num(); ++Index)
			{
				const FHistoryPoint& Previous = Route.Points[Index - 1];
				const FHistoryPoint& Point = Route.Points[Index];
				const float Segment = Point.PositionOnTimeline - Previous.PositionOnTimeline;
				const auto PositionAt = [&](float Along)
				{
					return FMath::Lerp(Previous.Position, Point.Position,
						(Along - Previous.PositionOnTimeline) / Segment) * Scale;
				};
				if (!bStemFinished)
				{
					bStemFinished = StemDistance <= Point.PositionOnTimeline;
					Stem.Add(bStemFinished ? PositionAt(StemDistance) : Point.Position * Scale);
				}
				if (Distance <= Point.PositionOnTimeline)
				{
					Tip = PositionAt(Distance);
					break;
				}
			}

			const FVector2f Axis = (Tip - Stem.Last()).GetSafeNormal();
			const FVector2f Neck = Tip - Axis * HeadLength * Scale;
			const FVector2f Wings(-Axis.Y * HeadLength * Scale * 0.54f, Axis.X * HeadLength * Scale * 0.54f);
			const float Thickness = FMath::Clamp(2.5f * Scale, 1.5f, 4.0f);
			const FLinearColor Outline(0.014f, 0.011f, 0.009f, 0.84f * Tint.A);
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry, Stem, ESlateDrawEffect::None, Outline, true, Thickness + 1.5f);
			FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry, MoveTemp(Stem), ESlateDrawEffect::None, Tint, true, Thickness);

			const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
			const FColor Color = Tint.ToFColorSRGB();
			const int32 FirstVertex = HeadVertices.Num();
			HeadVertices.Add(FSlateVertex::Make(Transform, Tip, FVector2f::ZeroVector, Color));
			HeadVertices.Add(FSlateVertex::Make(Transform, Neck + Wings, FVector2f::ZeroVector, Color));
			HeadVertices.Add(FSlateVertex::Make(Transform, Neck - Wings, FVector2f::ZeroVector, Color));
			HeadIndices.Add(static_cast<SlateIndex>(FirstVertex));
			HeadIndices.Add(static_cast<SlateIndex>(FirstVertex + 1));
			HeadIndices.Add(static_cast<SlateIndex>(FirstVertex + 2));
		}

		void DrawEvent(const FPhase& Phase, float Age, float Scale, const FGeometry& Geometry,
			const FPaintArgs& PaintArgs, const FSlateRect& CullingRect,
			const StrategicMapLoadingScreen::FPlacedBackground& Placement, const FSlateBrush* Brush,
			FSlateWindowElementList& Elements, int32 Layer) const
		{
			const float Fade = 1.0f - FMath::SmoothStep(2.62f, 3.0f, Age);
			const float Radius = FMath::Lerp(4.0f, 14.0f, FMath::SmoothStep(0.0f, 0.26f, Age)) * Scale;
			const FVector2f Anchor = FVector2f(Placement.Origin) + Phase.Markers[0] * Scale;
			const FSlateRect& Map = Placement.GameRect;
			const float Padding = Font.Size * 0.6f;
			const float CardWidth = FMath::Min(Font.Size * 23.0f, (Map.Right - Map.Left) * 0.44f);
			const float WrapWidth = FMath::Max(CardWidth - Padding * 2.0f, 1.0f);
			const float CardOpacity = Fade * FMath::SmoothStep(0.43f, 0.66f, Age);
			float TitleHeight = HeadingFont.Size;
			float DetailHeight = Font.Size;
			FEventLabels* Labels = nullptr;
			if (CardOpacity > 0.0f)
			{
				Labels = &EventLabels.FindOrAdd(&Phase);
				if (bPreparedText)
				{
					TitleHeight = Labels->PreparedTitle->Size.Y;
					DetailHeight = Labels->PreparedDetail->Size.Y;
				}
				else
				{
					if (!Labels->Title)
					{
						Labels->Title = SNew(STextBlock)
							.Text(Phase.EventName)
							.Font(HeadingFont)
							.ColorAndOpacity(FSlateColor(FLinearColor(FColor(255, 245, 222))))
							.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
							.Visibility(EVisibility::HitTestInvisible);
						Labels->Detail = SNew(STextBlock)
							.Text(Phase.EventDetail)
							.Font(Font)
							.ColorAndOpacity(FSlateColor(FLinearColor(FColor(206, 227, 224))))
							.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping)
							.Visibility(EVisibility::HitTestInvisible);
					}
					if (Labels->WrapWidth != WrapWidth)
					{
						Labels->WrapWidth = WrapWidth;
						Labels->Title->SetWrapTextAt(WrapWidth);
						Labels->Detail->SetWrapTextAt(WrapWidth);
					}
					const float LayoutScale = Geometry.GetAccumulatedLayoutTransform().GetScale();
					Labels->Title->SlatePrepass(LayoutScale);
					Labels->Detail->SlatePrepass(LayoutScale);
					TitleHeight = static_cast<float>(Labels->Title->GetDesiredSize().Y);
					DetailHeight = static_cast<float>(Labels->Detail->GetDesiredSize().Y);
				}
			}
			const float TitleY = Padding + Font.Size;
			const float DetailY = TitleY + TitleHeight + Padding * 0.55f;
			const FVector2f Size(CardWidth, FMath::Max(
				HeadingFont.Size + Font.Size * 2.0f + Padding * 3.1f,
				DetailY + DetailHeight + Padding * 0.6f));
			const bool bToRight = Map.Right - Anchor.X >= Anchor.X - Map.Left;
			const float Reach = FMath::Max(52.0f * Scale, Padding * 4.0f);
			const float DesiredX = bToRight ? Anchor.X + Reach : Anchor.X - Reach - Size.X;
			const FVector2f Origin(
				FMath::Clamp(DesiredX, static_cast<float>(Map.Left) + Padding, static_cast<float>(Map.Right) - Size.X - Padding),
				FMath::Clamp(Anchor.Y - Size.Y * 0.70f, static_cast<float>(Map.Top) + Padding,
					static_cast<float>(Map.Bottom) - Size.Y - Padding));
			const FVector2f Edge(bToRight ? Origin.X : Origin.X + Size.X, Origin.Y + Size.Y * 0.44f);
			const FVector2f Elbow(FMath::Lerp(Anchor.X, Edge.X, 0.58f), Edge.Y);
			const FVector2f From = Anchor + (Elbow - Anchor).GetSafeNormal() * Radius;
			const FPaintGeometry WholeWidget = Geometry.ToPaintGeometry();

			FLinearColor Accent(FColor(241, 201, 134));
			Accent.A = Fade;
			TArray<FVector2f> Ring;
			Ring.Reserve(25);
			for (int32 Index = 0; Index <= 24; ++Index)
			{
				const float Angle = 2.0f * UE_PI * static_cast<float>(Index) / 24.0f;
				Ring.Add(Anchor + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
			FSlateDrawElement::MakeLines(Elements, Layer, WholeWidget, MoveTemp(Ring),
				ESlateDrawEffect::None, Accent, true, 1.5f);

			const float Stroke = FMath::SmoothStep(0.12f, 0.55f, Age);
			if (Stroke > 0.0f)
			{
				const float Diagonal = FVector2f::Distance(From, Elbow);
				const float Horizontal = FVector2f::Distance(Elbow, Edge);
				const float VisibleLength = Stroke * (Diagonal + Horizontal);
				TArray<FVector2f> Leader = {From};
				if (VisibleLength < Diagonal)
				{
					Leader.Add(FMath::Lerp(From, Elbow, VisibleLength / Diagonal));
				}
				else
				{
					Leader.Add(Elbow);
					Leader.Add(FMath::Lerp(Elbow, Edge, (VisibleLength - Diagonal) / FMath::Max(Horizontal, 0.01f)));
				}
				FSlateDrawElement::MakeLines(Elements, Layer, WholeWidget, MoveTemp(Leader),
					ESlateDrawEffect::None, Accent, true, 1.3f);
			}

			if (!Labels)
			{
				return;
			}
			const auto At = [&](FVector2f Position, FVector2f Extent)
			{
				return Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Position));
			};
			FLinearColor Card(FColor(16, 45, 48));
			Card.A = CardOpacity * 0.96f;
			Accent.A = CardOpacity;
			FSlateDrawElement::MakeBox(Elements, Layer + 1, At(Origin, Size), Brush, ESlateDrawEffect::None, Card);
			const FVector2f Stripe(bToRight ? Origin.X : Origin.X + Size.X - 2.0f, Origin.Y);
			FSlateDrawElement::MakeBox(Elements, Layer + 2, At(Stripe, FVector2f(2.0f, Size.Y)),
				Brush, ESlateDrawEffect::None, Accent);
			FSlateDrawElement::MakeText(Elements, Layer + 3, At(Origin + FVector2f(Padding, Padding * 0.60f), Size),
				Phase.EventDate, Font, ESlateDrawEffect::None, Accent);
			if (bPreparedText)
			{
				FLinearColor TitleTint(FColor(255, 245, 222));
				FLinearColor DetailTint(FColor(206, 227, 224));
				TitleTint.A = DetailTint.A = CardOpacity;
				Labels->PreparedTitle->Draw(Geometry, Elements, Layer + 3, Origin + FVector2f(Padding, TitleY),
					TitleTint, ETextJustify::Left, WrapWidth);
				Labels->PreparedDetail->Draw(Geometry, Elements, Layer + 3, Origin + FVector2f(Padding, DetailY),
					DetailTint, ETextJustify::Left, WrapWidth);
			}
			else
			{
				FWidgetStyle TextStyle;
				TextStyle.BlendOpacity(CardOpacity);
				Labels->Title->Paint(PaintArgs, Geometry.MakeChild(FVector2f(WrapWidth, TitleHeight),
					FSlateLayoutTransform(Origin + FVector2f(Padding, TitleY))), CullingRect, Elements, Layer + 3, TextStyle, true);
				Labels->Detail->Paint(PaintArgs, Geometry.MakeChild(FVector2f(WrapWidth, DetailHeight),
					FSlateLayoutTransform(Origin + FVector2f(Padding, DetailY))), CullingRect, Elements, Layer + 3, TextStyle, true);
			}
		}

		void DrawMonth(float Seconds, const FGeometry& Geometry, const FSlateRect& Map, const FSlateBrush* Brush,
			FSlateWindowElementList& Elements, int32 Layer) const
		{
			const int32 ElapsedMonths = FMath::FloorToInt(Seconds);
			if (ElapsedMonths != DisplayedMonths)
			{
				const int32 CalendarMonth = (bEurope ? 8 : 6) + ElapsedMonths;
				const int32 Year = (bEurope ? 1939 : 1937) + CalendarMonth / 12;
				DisplayedMonth = FText::AsCultureInvariant(FString::Printf(TEXT("%d.%02d"), Year, CalendarMonth % 12 + 1));
				DisplayedMonths = ElapsedMonths;
			}
			const float Padding = Font.Size * 0.6f;
			const FVector2f DateSize(HeadingFont.Size * 7.0f, HeadingFont.Size + Padding * 2.0f);
			const FVector2f Origin(Map.Right - DateSize.X - Padding * 2.0f, Map.Bottom - DateSize.Y - Padding * 2.0f);
			FSlateDrawElement::MakeBox(Elements, Layer,
				Geometry.ToPaintGeometry(DateSize, FSlateLayoutTransform(Origin)), Brush,
				ESlateDrawEffect::None, FLinearColor(FColor(20, 23, 24, 229)));
			FSlateDrawElement::MakeText(Elements, Layer + 1,
				Geometry.ToPaintGeometry(DateSize, FSlateLayoutTransform(Origin + FVector2f(Padding, Padding * 0.7f))),
				DisplayedMonth, HeadingFont, ESlateDrawEffect::None, FLinearColor(FColor(255, 245, 222)));
		}

		static const TArray<FArea>& GetStartingControl(bool bEurope)
		{
			static const TArray<FArea> EastAsia =
			{
				{{
					{{1438.45f, 437.87f}, 0.0f}, {{1438.34f, 442.32f}, 0.0f}, {{1427.16f, 446.49f}, 0.0f}, {{1423.53f, 444.62f}, 0.0f},
					{{1426.76f, 440.51f}, 0.0f}
				}, {
					3, 4, 0, 0, 1, 2, 2, 3, 0
				}},
				{{
					{{1419.63f, 416.19f}, 0.0f}, {{1423.95f, 413.17f}, 0.0f}, {{1424.1f, 416.18f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1418.75f, 409.4f}, 0.0f}, {{1416.11f, 405.77f}, 0.0f}, {{1417.45f, 404.43f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1418.51f, 332.4f}, 0.0f}, {{1417.68f, 335.71f}, 0.0f}, {{1415.38f, 331.84f}, 0.0f}, {{1416.08f, 330.47f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1409.06f, 28.0f}, 0.0f}, {{1411.74f, 31.36f}, 0.0f}, {{1426.99f, 34.01f}, 0.0f}, {{1449.66f, 41.78f}, 0.0f},
					{{1456.48f, 69.62f}, 0.0f}, {{1488.39f, 65.36f}, 0.0f}, {{1523.09f, 49.41f}, 0.0f}, {{1518.22f, 71.09f}, 0.0f},
					{{1514.36f, 95.6f}, 0.0f}, {{1502.36f, 133.23f}, 0.0f}, {{1478.86f, 141.43f}, 0.0f}, {{1487.89f, 177.42f}, 0.0f},
					{{1481.19f, 203.8f}, 0.0f}, {{1479.66f, 203.94f}, 0.0f}, {{1482.43f, 206.9f}, 0.0f}, {{1474.52f, 211.19f}, 0.0f},
					{{1467.47f, 224.37f}, 0.0f}, {{1469.98f, 245.99f}, 0.0f}, {{1432.22f, 280.79f}, 0.0f}, {{1433.42f, 286.65f}, 0.0f},
					{{1431.23f, 293.38f}, 0.0f}, {{1439.3f, 295.57f}, 0.0f}, {{1452.43f, 305.71f}, 0.0f}, {{1478.74f, 342.32f}, 0.0f},
					{{1482.07f, 367.7f}, 0.0f}, {{1485.52f, 367.27f}, 0.0f}, {{1485.66f, 369.89f}, 0.0f}, {{1481.27f, 390.12f}, 0.0f},
					{{1467.08f, 394.02f}, 0.0f}, {{1466.46f, 400.0f}, 0.0f}, {{1457.56f, 397.22f}, 0.0f}, {{1451.14f, 399.7f}, 0.0f},
					{{1451.87f, 405.58f}, 0.0f}, {{1445.13f, 403.76f}, 0.0f}, {{1447.27f, 408.57f}, 0.0f}, {{1444.55f, 413.01f}, 0.0f},
					{{1441.17f, 411.28f}, 0.0f}, {{1442.08f, 405.84f}, 0.0f}, {{1435.75f, 414.62f}, 0.0f}, {{1432.58f, 413.1f}, 0.0f},
					{{1428.49f, 418.57f}, 0.0f}, {{1421.96f, 410.11f}, 0.0f}, {{1427.28f, 408.93f}, 0.0f}, {{1428.35f, 405.59f}, 0.0f},
					{{1424.78f, 405.99f}, 0.0f}, {{1421.19f, 397.94f}, 0.0f}, {{1426.67f, 386.74f}, 0.0f}, {{1423.88f, 385.1f}, 0.0f},
					{{1428.65f, 378.85f}, 0.0f}, {{1423.46f, 371.91f}, 0.0f}, {{1420.88f, 358.74f}, 0.0f}, {{1414.04f, 357.47f}, 0.0f},
					{{1419.96f, 350.84f}, 0.0f}, {{1428.26f, 354.59f}, 0.0f}, {{1430.03f, 351.46f}, 0.0f}, {{1424.63f, 345.58f}, 0.0f},
					{{1419.42f, 332.82f}, 0.0f}, {{1420.48f, 330.96f}, 0.0f}, {{1415.08f, 329.16f}, 0.0f}, {{1410.42f, 333.11f}, 0.0f},
					{{1402.81f, 327.73f}, 0.0f}, {{1395.3f, 335.11f}, 0.0f}, {{1394.05f, 332.21f}, 0.0f}, {{1387.4f, 330.62f}, 0.0f},
					{{1391.35f, 326.42f}, 0.0f}, {{1380.96f, 326.19f}, 0.0f}, {{1387.35f, 314.71f}, 0.0f}, {{1396.63f, 310.5f}, 0.0f},
					{{1388.7f, 308.25f}, 0.0f}, {{1392.13f, 295.62f}, 0.0f}, {{1390.53f, 289.72f}, 0.0f}, {{1378.5f, 284.99f}, 0.0f},
					{{1376.19f, 288.85f}, 0.0f}, {{1369.82f, 282.01f}, 0.0f}, {{1370.03f, 277.68f}, 0.0f}, {{1370.0f, 277.69f}, 0.0f},
					{{1369.84f, 279.54f}, 0.0f}, {{1369.58f, 279.37f}, 0.0f}, {{1368.2f, 281.72f}, 0.0f}, {{1365.25f, 284.09f}, 0.0f},
					{{1358.57f, 285.14f}, 0.0f}, {{1356.53f, 283.96f}, 0.0f}, {{1356.1f, 284.15f}, 0.0f}, {{1355.62f, 284.92f}, 0.0f},
					{{1355.15f, 286.35f}, 0.0f}, {{1353.43f, 286.95f}, 0.0f}, {{1350.67f, 287.3f}, 0.0f}, {{1349.21f, 288.33f}, 0.0f},
					{{1349.13f, 288.45f}, 0.0f}, {{1346.52f, 288.52f}, 0.0f}, {{1343.28f, 289.99f}, 0.0f}, {{1328.22f, 306.79f}, 0.0f},
					{{1317.54f, 312.81f}, 0.0f}, {{1308.58f, 309.05f}, 0.0f}, {{1321.06f, 292.33f}, 0.0f}, {{1310.98f, 279.54f}, 0.0f},
					{{1298.8f, 265.32f}, 0.0f}, {{1281.65f, 285.17f}, 0.0f}, {{1257.26f, 285.15f}, 0.0f}, {{1239.98f, 274.05f}, 0.0f},
					{{1232.17f, 256.06f}, 0.0f}, {{1214.86f, 239.97f}, 0.0f}, {{1219.41f, 209.09f}, 0.0f}, {{1242.51f, 179.75f}, 0.0f},
					{{1236.86f, 145.79f}, 0.0f}, {{1226.79f, 124.3f}, 0.0f}, {{1219.28f, 88.06f}, 0.0f}, {{1226.03f, 44.94f}, 0.0f},
					{{1265.08f, 29.84f}, 0.0f}, {{1265.33f, 28.0f}, 0.0f}
				}, {
					108, 109, 0, 1, 2, 3, 5, 6, 7, 7, 8, 9, 10, 11, 12,
					13, 14, 15, 16, 17, 18, 18, 19, 20, 20, 21, 22, 22, 23, 24,
					24, 25, 26, 26, 27, 28, 28, 29, 30, 31, 32, 33, 33, 34, 35,
					35, 36, 37, 37, 38, 39, 39, 40, 41, 43, 44, 45, 46, 47, 48,
					48, 49, 50, 50, 51, 52, 54, 55, 56, 58, 59, 60, 60, 61, 62,
					62, 63, 64, 64, 65, 66, 67, 68, 69, 71, 72, 73, 75, 76, 77,
					77, 78, 79, 79, 80, 81, 83, 84, 85, 87, 88, 89, 90, 91, 92,
					92, 93, 94, 96, 97, 98, 98, 99, 100, 100, 101, 102, 104, 105, 106,
					106, 107, 108, 108, 0, 1, 1, 3, 4, 4, 5, 7, 7, 9, 10,
					10, 12, 13, 15, 16, 18, 20, 22, 24, 24, 26, 28, 33, 35, 37,
					37, 39, 41, 43, 45, 46, 48, 50, 52, 54, 56, 57, 60, 62, 64,
					64, 66, 67, 67, 69, 70, 71, 73, 74, 75, 77, 79, 82, 83, 85,
					86, 87, 89, 90, 92, 94, 96, 98, 100, 100, 102, 103, 104, 106, 108,
					108, 1, 4, 4, 7, 10, 10, 13, 15, 20, 24, 28, 37, 41, 42,
					43, 46, 48, 48, 52, 53, 60, 64, 67, 70, 71, 74, 75, 79, 81,
					82, 85, 86, 89, 90, 94, 96, 100, 103, 103, 104, 108, 108, 4, 10,
					10, 15, 18, 20, 28, 30, 33, 37, 42, 48, 53, 54, 58, 60, 67,
					74, 75, 81, 82, 86, 89, 89, 94, 95, 95, 96, 103, 103, 108, 10,
					20, 30, 31, 31, 33, 42, 43, 48, 54, 57, 58, 67, 74, 81, 82,
					82, 89, 95, 95, 103, 10, 31, 42, 43, 57, 67, 70, 74, 82, 95,
					31, 43, 54, 74, 95, 10, 20, 31, 54, 70, 74, 10, 20, 54, 57,
					70, 10, 18, 18, 20, 57, 57, 70, 18
				}, 97.613f},
				{{
					{{1458.85f, 402.59f}, 0.0f}, {{1458.93f, 405.08f}, 0.0f}, {{1455.1f, 404.85f}, 0.0f}, {{1453.81f, 401.43f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1471.08f, 402.84f}, 0.0f}, {{1467.41f, 400.01f}, 0.0f}, {{1471.71f, 395.68f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1561.76f, 351.47f}, 0.0f}, {{1559.22f, 352.56f}, 0.0f}, {{1558.04f, 349.79f}, 0.0f}, {{1559.63f, 348.3f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1654.98f, 283.9f}, 0.0f}, {{1649.58f, 291.38f}, 0.0f}, {{1650.63f, 287.44f}, 0.0f}, {{1648.57f, 285.03f}, 0.0f},
					{{1652.06f, 277.96f}, 0.0f}, {{1652.55f, 284.19f}, 0.0f}
				}, {
					5, 0, 1, 2, 3, 4, 5, 1, 2, 2, 4, 5
				}},
				{{
					{{1602.82f, 387.17f}, 0.0f}, {{1600.75f, 396.43f}, 0.0f}, {{1597.09f, 394.74f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1528.11f, 509.95f}, 0.0f}, {{1524.26f, 510.44f}, 0.0f}, {{1522.59f, 507.5f}, 0.0f}, {{1528.12f, 506.71f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1534.93f, 505.55f}, 0.0f}, {{1532.83f, 504.63f}, 0.0f}, {{1535.55f, 494.37f}, 0.0f}, {{1536.16f, 499.06f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1511.77f, 458.88f}, 0.0f}, {{1507.03f, 462.01f}, 0.0f}, {{1507.12f, 454.87f}, 0.0f}, {{1510.39f, 453.92f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1486.91f, 412.37f}, 0.0f}, {{1484.25f, 416.3f}, 0.0f}, {{1484.25f, 411.8f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1487.68f, 410.5f}, 0.0f}, {{1485.15f, 410.41f}, 0.0f}, {{1487.87f, 401.94f}, 0.0f}, {{1488.89f, 405.55f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1477.81f, 451.97f}, 0.0f}, {{1481.54f, 452.04f}, 0.0f}, {{1483.08f, 454.68f}, 0.0f}, {{1478.96f, 456.41f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1516.69f, 453.7f}, 0.0f}, {{1513.46f, 456.62f}, 0.0f}, {{1512.23f, 455.68f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1650.13f, 88.33f}, 0.0f}, {{1651.11f, 92.91f}, 0.0f}, {{1648.54f, 88.35f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1656.78f, 95.37f}, 0.0f}, {{1653.91f, 95.24f}, 0.0f}, {{1653.34f, 93.99f}, 0.0f}, {{1655.16f, 92.78f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1646.62f, 178.97f}, 0.0f}, {{1644.57f, 176.74f}, 0.0f}, {{1646.65f, 175.27f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1588.93f, 389.98f}, 0.0f}, {{1587.93f, 393.05f}, 0.0f}, {{1586.05f, 390.89f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1486.32f, 449.45f}, 0.0f}, {{1484.27f, 446.86f}, 0.0f}, {{1486.05f, 442.0f}, 0.0f}, {{1488.03f, 445.32f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1699.5f, 103.42f}, 0.0f}, {{1699.5f, 159.02f}, 0.0f}, {{1685.84f, 155.68f}, 0.0f}, {{1678.05f, 158.69f}, 0.0f},
					{{1671.92f, 165.85f}, 0.0f}, {{1665.37f, 161.87f}, 0.0f}, {{1661.18f, 162.88f}, 0.0f}, {{1660.27f, 170.23f}, 0.0f},
					{{1678.8f, 178.41f}, 0.0f}, {{1669.73f, 180.53f}, 0.0f}, {{1665.07f, 191.36f}, 0.0f}, {{1660.64f, 192.02f}, 0.0f},
					{{1658.93f, 180.74f}, 0.0f}, {{1651.42f, 172.92f}, 0.0f}, {{1649.77f, 165.24f}, 0.0f}, {{1657.5f, 153.28f}, 0.0f},
					{{1654.29f, 144.79f}, 0.0f}, {{1668.55f, 144.28f}, 0.0f}, {{1672.04f, 140.64f}, 0.0f}, {{1669.74f, 131.51f}, 0.0f},
					{{1669.77f, 108.89f}, 0.0f}, {{1668.34f, 102.98f}, 0.0f}, {{1661.48f, 93.07f}, 0.0f}, {{1661.05f, 86.58f}, 0.0f},
					{{1664.85f, 82.57f}, 0.0f}, {{1687.91f, 98.57f}, 0.0f}
				}, {
					25, 0, 1, 3, 4, 5, 7, 8, 9, 9, 10, 11, 12, 13, 14,
					15, 16, 17, 18, 19, 20, 21, 22, 23, 23, 24, 25, 25, 1, 2,
					2, 3, 5, 7, 9, 11, 12, 14, 15, 21, 23, 25, 25, 2, 5,
					7, 11, 12, 20, 21, 25, 6, 7, 12, 18, 20, 25, 6, 12, 15,
					18, 25, 5, 5, 6, 15, 17, 18, 5, 5, 15, 17
				}},
				{{
					{{1527.64f, 424.17f}, 0.0f}, {{1538.52f, 422.51f}, 0.0f}, {{1536.49f, 431.29f}, 0.0f}, {{1544.09f, 430.63f}, 0.0f},
					{{1543.61f, 434.23f}, 0.0f}, {{1547.79f, 439.66f}, 0.0f}, {{1542.22f, 451.25f}, 0.0f}, {{1539.38f, 478.99f}, 0.0f},
					{{1533.56f, 479.01f}, 0.0f}, {{1534.82f, 483.48f}, 0.0f}, {{1526.83f, 490.81f}, 0.0f}, {{1526.29f, 473.13f}, 0.0f},
					{{1522.11f, 477.4f}, 0.0f}, {{1524.17f, 486.99f}, 0.0f}, {{1513.9f, 482.5f}, 0.0f}, {{1516.9f, 481.01f}, 0.0f},
					{{1516.97f, 477.13f}, 0.0f}, {{1513.52f, 473.31f}, 0.0f}, {{1512.54f, 465.18f}, 0.0f}, {{1520.1f, 450.55f}, 0.0f},
					{{1516.95f, 450.03f}, 0.0f}, {{1517.36f, 445.49f}, 0.0f}, {{1509.6f, 437.69f}, 0.0f}, {{1507.53f, 439.85f}, 0.0f},
					{{1509.45f, 446.09f}, 0.0f}, {{1512.63f, 445.61f}, 0.0f}, {{1513.47f, 449.37f}, 0.0f}, {{1507.18f, 448.47f}, 0.0f},
					{{1501.84f, 454.32f}, 0.0f}, {{1502.54f, 450.26f}, 0.0f}, {{1498.27f, 442.26f}, 0.0f}, {{1505.58f, 446.61f}, 0.0f},
					{{1495.58f, 438.1f}, 0.0f}, {{1516.84f, 417.39f}, 0.0f}, {{1521.99f, 418.07f}, 0.0f}
				}, {
					33, 34, 0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 6, 7, 8,
					8, 9, 10, 13, 14, 15, 16, 17, 18, 19, 20, 21, 24, 25, 26,
					27, 28, 29, 29, 30, 31, 32, 33, 0, 2, 4, 6, 6, 8, 10,
					12, 13, 15, 16, 18, 19, 24, 26, 27, 27, 29, 31, 32, 0, 2,
					2, 6, 10, 11, 12, 15, 15, 16, 19, 23, 24, 27, 2, 10, 11,
					11, 15, 19, 23, 27, 31, 2, 11, 19, 23, 31, 32, 2, 19, 21,
					22, 23, 32, 2, 21, 22, 22, 32, 2
				}},
				{{
					{{1582.02f, 396.05f}, 0.0f}, {{1596.79f, 396.55f}, 0.0f}, {{1600.8f, 406.38f}, 0.0f}, {{1594.29f, 413.07f}, 0.0f},
					{{1591.87f, 422.88f}, 0.0f}, {{1586.32f, 418.64f}, 0.0f}, {{1579.24f, 418.25f}, 0.0f}, {{1572.69f, 423.28f}, 0.0f},
					{{1565.18f, 440.25f}, 0.0f}, {{1561.72f, 440.54f}, 0.0f}, {{1562.55f, 436.79f}, 0.0f}, {{1558.0f, 437.16f}, 0.0f},
					{{1554.17f, 424.5f}, 0.0f}, {{1546.59f, 428.04f}, 0.0f}, {{1557.89f, 417.2f}, 0.0f}, {{1562.22f, 406.0f}, 0.0f},
					{{1568.27f, 409.18f}, 0.0f}, {{1575.95f, 405.7f}, 0.0f}, {{1575.37f, 399.92f}, 0.0f}
				}, {
					17, 18, 0, 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12,
					12, 13, 14, 14, 15, 16, 17, 0, 2, 2, 3, 5, 7, 9, 10,
					10, 12, 14, 14, 16, 17, 17, 2, 5, 7, 10, 14, 17, 5, 6,
					6, 7, 14, 14, 17, 6
				}},
				{{
					{{1677.01f, 186.91f}, 0.0f}, {{1687.28f, 186.86f}, 0.0f}, {{1691.73f, 203.95f}, 0.0f}, {{1699.5f, 210.92f}, 0.0f},
					{{1699.5f, 356.79f}, 0.0f}, {{1699.35f, 356.95f}, 0.0f}, {{1696.67f, 347.46f}, 0.0f}, {{1699.5f, 340.84f}, 0.0f},
					{{1699.5f, 338.84f}, 0.0f}, {{1694.62f, 338.36f}, 0.0f}, {{1692.44f, 345.48f}, 0.0f}, {{1694.52f, 351.88f}, 0.0f},
					{{1689.57f, 349.08f}, 0.0f}, {{1685.16f, 350.65f}, 0.0f}, {{1684.47f, 362.43f}, 0.0f}, {{1680.71f, 369.09f}, 0.0f},
					{{1677.93f, 360.33f}, 0.0f}, {{1679.68f, 358.6f}, 0.0f}, {{1675.38f, 356.97f}, 0.0f}, {{1667.64f, 372.61f}, 0.0f},
					{{1644.72f, 377.87f}, 0.0f}, {{1648.05f, 372.19f}, 0.0f}, {{1641.36f, 371.95f}, 0.0f}, {{1640.03f, 374.9f}, 0.0f},
					{{1638.94f, 367.19f}, 0.0f}, {{1636.98f, 367.21f}, 0.0f}, {{1633.42f, 377.69f}, 0.0f}, {{1641.81f, 382.38f}, 0.0f},
					{{1641.84f, 385.25f}, 0.0f}, {{1631.86f, 391.13f}, 0.0f}, {{1626.43f, 408.27f}, 0.0f}, {{1622.23f, 411.04f}, 0.0f},
					{{1616.87f, 410.33f}, 0.0f}, {{1607.95f, 400.19f}, 0.0f}, {{1606.02f, 393.23f}, 0.0f}, {{1610.88f, 383.73f}, 0.0f},
					{{1596.33f, 382.62f}, 0.0f}, {{1586.47f, 385.76f}, 0.0f}, {{1565.61f, 400.07f}, 0.0f}, {{1548.38f, 402.33f}, 0.0f},
					{{1546.94f, 415.11f}, 0.0f}, {{1537.65f, 411.07f}, 0.0f}, {{1520.88f, 415.56f}, 0.0f}, {{1519.18f, 408.45f}, 0.0f},
					{{1521.06f, 404.81f}, 0.0f}, {{1528.22f, 403.21f}, 0.0f}, {{1555.81f, 370.43f}, 0.0f}, {{1577.34f, 366.79f}, 0.0f},
					{{1600.35f, 356.29f}, 0.0f}, {{1604.55f, 361.26f}, 0.0f}, {{1615.79f, 356.93f}, 0.0f}, {{1618.84f, 352.12f}, 0.0f},
					{{1616.45f, 343.47f}, 0.0f}, {{1625.7f, 325.2f}, 0.0f}, {{1623.61f, 313.66f}, 0.0f}, {{1625.04f, 308.54f}, 0.0f},
					{{1633.69f, 303.01f}, 0.0f}, {{1627.63f, 314.93f}, 0.0f}, {{1631.5f, 321.47f}, 0.0f}, {{1636.53f, 322.61f}, 0.0f},
					{{1655.08f, 306.26f}, 0.0f}, {{1662.38f, 288.04f}, 0.0f}, {{1670.1f, 279.45f}, 0.0f}, {{1673.54f, 257.83f}, 0.0f},
					{{1673.67f, 238.03f}, 0.0f}, {{1670.8f, 232.6f}, 0.0f}, {{1665.58f, 232.15f}, 0.0f}, {{1668.4f, 222.41f}, 0.0f},
					{{1664.79f, 212.32f}, 0.0f}, {{1669.48f, 206.51f}, 0.0f}, {{1668.78f, 196.44f}, 0.0f}, {{1673.49f, 196.14f}, 0.0f},
					{{1678.29f, 204.65f}, 0.0f}, {{1681.0f, 200.98f}, 0.0f}, {{1684.8f, 201.54f}, 0.0f}, {{1684.82f, 192.87f}, 0.0f},
					{{1677.09f, 196.71f}, 0.0f}, {{1676.31f, 193.84f}, 0.0f}
				}, {
					76, 77, 0, 4, 5, 6, 10, 11, 12, 13, 14, 15, 15, 16, 17,
					18, 19, 20, 22, 23, 24, 26, 27, 28, 29, 30, 31, 31, 32, 33,
					33, 34, 35, 37, 38, 39, 39, 40, 41, 41, 42, 43, 43, 44, 45,
					45, 46, 47, 47, 48, 49, 51, 52, 53, 53, 54, 55, 55, 56, 57,
					60, 61, 62, 65, 66, 67, 67, 68, 69, 69, 70, 71, 72, 73, 74,
					75, 76, 0, 4, 6, 7, 9, 10, 12, 13, 15, 17, 18, 20, 21,
					21, 22, 24, 26, 28, 29, 29, 31, 33, 39, 41, 43, 45, 47, 49,
					53, 55, 57, 64, 65, 67, 67, 69, 71, 75, 0, 1, 9, 12, 13,
					13, 17, 18, 18, 21, 24, 26, 29, 33, 37, 39, 43, 43, 45, 49,
					53, 57, 58, 64, 67, 71, 74, 75, 1, 9, 13, 18, 18, 24, 25,
					25, 26, 33, 37, 43, 49, 51, 53, 58, 64, 71, 72, 74, 1, 2,
					9, 18, 25, 25, 33, 35, 36, 37, 49, 51, 58, 59, 63, 64, 72,
					72, 74, 2, 25, 35, 36, 36, 49, 50, 51, 59, 60, 63, 72, 2,
					9, 25, 36, 50, 51, 60, 62, 63, 2, 9, 36, 50, 62, 2, 3,
					9, 50, 60, 8, 9, 60, 8, 60, 62, 8, 62, 3
				}},
				{{
					{{1401.67f, 669.89f}, 0.0f}, {{1400.6f, 673.97f}, 0.0f}, {{1398.35f, 674.4f}, 0.0f}, {{1397.02f, 672.27f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1393.7f, 674.39f}, 0.0f}, {{1387.96f, 676.68f}, 0.0f}, {{1387.89f, 675.93f}, 0.0f}, {{1389.84f, 673.34f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1427.67f, 662.0f}, 0.0f}, {{1423.67f, 662.61f}, 0.0f}, {{1423.73f, 659.07f}, 0.0f}, {{1425.03f, 660.66f}, 0.0f}
				}, {
					3, 0, 1, 1, 2, 3
				}},
				{{
					{{1487.07f, 607.49f}, 0.0f}, {{1478.81f, 613.77f}, 0.0f}, {{1478.13f, 621.23f}, 0.0f}, {{1474.88f, 623.06f}, 0.0f},
					{{1479.05f, 607.34f}, 0.0f}, {{1483.4f, 607.52f}, 0.0f}, {{1486.35f, 601.72f}, 0.0f}
				}, {
					5, 6, 0, 1, 2, 3, 5, 0, 1, 1, 3, 4, 4, 5, 1
				}, 95.7f},
				{{
					{{1500.58f, 578.64f}, 0.0f}, {{1498.38f, 578.72f}, 0.0f}, {{1498.05f, 574.41f}, 0.0f}, {{1498.99f, 573.99f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1513.48f, 556.65f}, 0.0f}, {{1507.54f, 567.38f}, 0.0f}, {{1502.7f, 564.85f}, 0.0f}
				}, {
					1, 2, 0
				}},
				{{
					{{1506.67f, 568.07f}, 0.0f}, {{1504.65f, 568.41f}, 0.0f}, {{1503.49f, 566.22f}, 0.0f}, {{1504.98f, 566.46f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1328.23f, 722.4f}, 0.0f}, {{1325.03f, 740.1f}, 0.0f}, {{1322.71f, 739.43f}, 0.0f}, {{1306.12f, 711.46f}, 0.0f},
					{{1306.71f, 697.33f}, 0.0f}, {{1326.17f, 661.62f}, 0.0f}, {{1338.54f, 654.85f}, 0.0f}, {{1346.63f, 662.01f}, 0.0f},
					{{1336.66f, 708.04f}, 0.0f}
				}, {
					7, 8, 0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 6, 7, 0,
					0, 2, 4, 4, 6, 0
				}},
				{{
					{{1266.09f, 676.85f}, 0.0f}, {{1266.74f, 679.55f}, 0.0f}, {{1263.55f, 679.08f}, 0.0f}, {{1263.35f, 678.07f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}},
				{{
					{{1699.5f, 28.0f}, 0.0f}, {{1699.5f, 47.95f}, 0.0f}, {{1681.3f, 49.17f}, 0.0f}, {{1678.71f, 65.2f}, 0.0f},
					{{1661.29f, 64.93f}, 0.0f}, {{1648.6f, 38.87f}, 0.0f}, {{1646.81f, 28.0f}, 0.0f}
				}, {
					5, 6, 0, 0, 1, 2, 2, 3, 4, 4, 5, 0, 0, 2, 4
				}, 97.774f}
			};
			static const TArray<FArea> Europe =
			{
				{{
					{{600.08f, 450.85f}, 0.0f}, {{601.67f, 441.85f}, 0.0f}, {{616.61f, 442.09f}, 0.0f}, {{627.31f, 413.31f}, 0.0f},
					{{647.38f, 415.38f}, 0.0f}, {{660.21f, 426.82f}, 0.0f}, {{666.35f, 422.33f}, 0.0f}, {{676.81f, 429.39f}, 0.0f},
					{{683.45f, 425.58f}, 0.0f}, {{692.55f, 421.8f}, 0.0f}, {{708.68f, 437.02f}, 0.0f}, {{727.12f, 432.25f}, 0.0f},
					{{742.23f, 424.7f}, 0.0f}, {{761.82f, 420.83f}, 0.0f}, {{760.62f, 435.81f}, 0.0f}, {{755.01f, 446.39f}, 0.0f},
					{{748.98f, 457.19f}, 0.0f}, {{737.72f, 465.01f}, 0.0f}, {{733.29f, 477.47f}, 0.0f}, {{734.36f, 488.84f}, 0.0f},
					{{742.35f, 498.58f}, 0.0f}, {{760.17f, 503.92f}, 0.0f}, {{773.92f, 517.29f}, 0.0f}, {{775.16f, 533.94f}, 0.0f},
					{{780.21f, 544.08f}, 0.0f}, {{782.61f, 552.57f}, 0.0f}, {{763.89f, 559.7f}, 0.0f}, {{751.49f, 574.24f}, 0.0f},
					{{756.32f, 584.98f}, 0.0f}, {{755.15f, 597.65f}, 0.0f}, {{745.38f, 613.3f}, 0.0f}, {{738.21f, 619.73f}, 0.0f},
					{{723.13f, 624.4f}, 0.0f}, {{702.7f, 629.6f}, 0.0f}, {{697.31f, 628.0f}, 0.0f}, {{676.54f, 622.43f}, 0.0f},
					{{652.84f, 615.87f}, 0.0f}, {{641.48f, 617.27f}, 0.0f}, {{627.12f, 599.09f}, 0.0f}, {{610.76f, 595.53f}, 0.0f},
					{{593.88f, 594.24f}, 0.0f}, {{596.34f, 577.7f}, 0.0f}, {{606.36f, 560.61f}, 0.0f}, {{596.07f, 558.1f}, 0.0f},
					{{578.54f, 544.75f}, 0.0f}, {{578.68f, 527.95f}, 0.0f}, {{575.92f, 511.55f}, 0.0f}, {{580.36f, 498.82f}, 0.0f},
					{{584.76f, 484.55f}, 0.0f}, {{596.76f, 476.98f}, 0.0f}, {{593.68f, 468.24f}, 0.0f}, {{599.69f, 459.98f}, 0.0f},
					{{600.22f, 452.4f}, 0.0f}
				}, {
					52, 0, 1, 2, 3, 4, 5, 6, 7, 7, 8, 9, 11, 12, 13,
					13, 14, 15, 15, 16, 17, 20, 21, 22, 23, 24, 25, 27, 28, 29,
					29, 30, 31, 31, 32, 33, 34, 35, 36, 36, 37, 38, 39, 40, 41,
					42, 43, 44, 45, 46, 47, 47, 48, 49, 49, 50, 51, 51, 52, 1,
					2, 4, 5, 7, 9, 10, 11, 13, 15, 20, 22, 23, 23, 25, 26,
					27, 29, 31, 31, 33, 34, 34, 36, 38, 38, 39, 41, 42, 44, 45,
					45, 47, 49, 51, 1, 2, 2, 5, 7, 10, 11, 15, 20, 23, 26,
					27, 31, 34, 34, 38, 41, 42, 45, 49, 49, 51, 2, 2, 7, 10,
					10, 15, 17, 19, 20, 26, 26, 27, 34, 34, 41, 42, 42, 49, 2,
					2, 10, 17, 19, 26, 34, 34, 42, 2, 2, 17, 18, 18, 19, 34,
					34, 2, 18
				}, 67.8f},
				{{
					{{784.67f, 438.96f}, 0.0f}, {{786.45f, 429.22f}, 0.0f}, {{789.13f, 422.46f}, 0.0f}, {{795.19f, 412.41f}, 0.0f},
					{{808.53f, 402.49f}, 0.0f}, {{832.78f, 423.85f}, 0.0f}, {{833.01f, 445.98f}, 0.0f}, {{808.74f, 454.8f}, 0.0f}
				}, {
					6, 7, 0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 6, 0, 2,
					2, 4, 6
				}},
				{{
					{{579.47f, 635.6f}, 0.0f}, {{592.93f, 637.04f}, 0.0f}, {{605.2f, 624.85f}, 0.0f}, {{605.4f, 629.95f}, 0.0f},
					{{614.51f, 640.85f}, 0.0f}, {{614.47f, 636.55f}, 0.0f}, {{620.66f, 624.84f}, 0.0f}, {{624.22f, 629.9f}, 0.0f},
					{{631.49f, 629.0f}, 0.0f}, {{633.75f, 632.54f}, 0.0f}, {{634.45f, 623.16f}, 0.0f}, {{640.36f, 624.79f}, 0.0f},
					{{641.21f, 616.87f}, 0.0f}, {{650.45f, 619.62f}, 0.0f}, {{655.05f, 614.83f}, 0.0f}, {{671.14f, 612.83f}, 0.0f},
					{{670.74f, 616.53f}, 0.0f}, {{674.59f, 622.55f}, 0.0f}, {{697.32f, 627.74f}, 0.0f}, {{691.57f, 634.17f}, 0.0f},
					{{695.99f, 636.39f}, 0.0f}, {{693.35f, 641.14f}, 0.0f}, {{700.03f, 650.66f}, 0.0f}, {{697.27f, 651.31f}, 0.0f},
					{{695.73f, 646.65f}, 0.0f}, {{688.27f, 646.48f}, 0.0f}, {{671.5f, 654.21f}, 0.0f}, {{670.45f, 659.34f}, 0.0f},
					{{675.55f, 666.43f}, 0.0f}, {{670.39f, 672.46f}, 0.0f}, {{672.65f, 685.14f}, 0.0f}, {{693.59f, 702.18f}, 0.0f},
					{{701.52f, 724.57f}, 0.0f}, {{711.36f, 735.9f}, 0.0f}, {{723.19f, 743.76f}, 0.0f}, {{742.04f, 744.55f}, 0.0f},
					{{737.15f, 754.31f}, 0.0f}, {{777.04f, 774.96f}, 0.0f}, {{787.25f, 785.51f}, 0.0f}, {{786.27f, 793.57f}, 0.0f},
					{{785.39f, 795.69f}, 0.0f}, {{780.08f, 792.99f}, 0.0f}, {{775.63f, 784.49f}, 0.0f}, {{766.48f, 783.28f}, 0.0f},
					{{762.18f, 779.3f}, 0.0f}, {{757.34f, 780.55f}, 0.0f}, {{749.8f, 798.65f}, 0.0f}, {{761.64f, 807.64f}, 0.0f},
					{{763.07f, 817.26f}, 0.0f}, {{752.12f, 822.52f}, 0.0f}, {{750.89f, 832.41f}, 0.0f}, {{741.27f, 844.36f}, 0.0f},
					{{734.58f, 844.5f}, 0.0f}, {{732.9f, 838.56f}, 0.0f}, {{736.46f, 835.31f}, 0.0f}, {{738.45f, 825.98f}, 0.0f},
					{{743.79f, 823.7f}, 0.0f}, {{743.99f, 819.11f}, 0.0f}, {{733.52f, 792.76f}, 0.0f}, {{719.05f, 786.54f}, 0.0f},
					{{718.99f, 780.73f}, 0.0f}, {{715.48f, 775.7f}, 0.0f}, {{707.25f, 777.41f}, 0.0f}, {{709.6f, 774.15f}, 0.0f},
					{{701.6f, 771.96f}, 0.0f}, {{695.77f, 761.19f}, 0.0f}, {{683.45f, 760.73f}, 0.0f}, {{674.86f, 754.79f}, 0.0f},
					{{656.8f, 733.47f}, 0.0f}, {{646.92f, 729.74f}, 0.0f}, {{648.27f, 726.81f}, 0.0f}, {{640.22f, 716.24f}, 0.0f},
					{{636.67f, 715.25f}, 0.0f}, {{633.01f, 692.65f}, 0.0f}, {{629.65f, 688.19f}, 0.0f}, {{607.11f, 676.35f}, 0.0f},
					{{592.15f, 688.9f}, 0.0f}, {{582.57f, 690.78f}, 0.0f}, {{586.13f, 681.02f}, 0.0f}, {{580.28f, 681.13f}, 0.0f},
					{{573.21f, 675.38f}, 0.0f}, {{572.63f, 670.87f}, 0.0f}, {{576.54f, 666.04f}, 0.0f}, {{576.14f, 663.19f}, 0.0f},
					{{570.38f, 656.44f}, 0.0f}, {{578.72f, 652.96f}, 0.0f}, {{580.29f, 649.52f}, 0.0f}, {{574.94f, 639.82f}, 0.0f}
				}, {
					86, 87, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 9, 10, 11,
					11, 12, 13, 13, 14, 15, 17, 18, 19, 19, 20, 21, 22, 23, 24,
					27, 28, 29, 30, 31, 32, 34, 35, 36, 36, 37, 38, 38, 39, 40,
					40, 41, 42, 42, 43, 44, 46, 47, 48, 49, 50, 51, 51, 52, 53,
					54, 55, 56, 58, 59, 60, 61, 62, 63, 63, 64, 65, 65, 66, 67,
					68, 69, 70, 71, 72, 73, 75, 76, 77, 78, 79, 80, 80, 81, 82,
					83, 84, 85, 86, 0, 1, 1, 3, 4, 4, 6, 7, 9, 11, 13,
					13, 15, 16, 17, 19, 21, 21, 22, 24, 33, 34, 36, 38, 40, 42,
					46, 48, 49, 49, 51, 53, 58, 60, 61, 61, 63, 65, 65, 67, 68,
					68, 70, 71, 75, 77, 78, 78, 80, 82, 82, 83, 85, 85, 86, 1,
					4, 7, 9, 9, 13, 16, 17, 21, 24, 36, 38, 42, 49, 53, 54,
					65, 68, 71, 75, 78, 82, 82, 85, 1, 9, 16, 17, 17, 24, 25,
					33, 36, 42, 49, 54, 56, 61, 65, 71, 75, 82, 1, 4, 9, 17,
					17, 25, 26, 33, 42, 44, 46, 49, 56, 61, 71, 73, 74, 75, 1,
					4, 17, 26, 33, 44, 45, 46, 56, 57, 58, 61, 73, 73, 74, 1,
					1, 4, 26, 33, 45, 46, 46, 57, 58, 58, 73, 1, 1, 26, 27,
					32, 33, 46, 46, 58, 1, 1, 27, 29, 30, 32, 46, 1, 29, 30,
					30, 46, 1
				}, 48.233f},
				{{
					{{633.57f, 718.74f}, 0.0f}, {{634.54f, 721.56f}, 0.0f}, {{628.88f, 719.4f}, 0.0f}
				}, {
					1, 2, 0
				}, 48.233f},
				{{
					{{731.56f, 837.43f}, 0.0f}, {{722.02f, 856.69f}, 0.0f}, {{726.03f, 866.86f}, 0.0f}, {{722.31f, 876.13f}, 0.0f},
					{{709.81f, 873.3f}, 0.0f}, {{704.89f, 867.02f}, 0.0f}, {{672.27f, 852.56f}, 0.0f}, {{668.3f, 846.75f}, 0.0f},
					{{674.57f, 837.77f}, 0.0f}, {{677.85f, 841.6f}, 0.0f}, {{685.74f, 837.84f}, 0.0f}, {{695.64f, 843.32f}, 0.0f},
					{{729.99f, 835.66f}, 0.0f}
				}, {
					11, 12, 0, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7, 8, 9,
					9, 10, 11, 11, 0, 1, 1, 3, 5, 5, 7, 9, 9, 11, 1,
					1, 5, 9
				}, 47.516f},
				{{
					{{616.72f, 763.34f}, 0.0f}, {{619.53f, 776.64f}, 0.0f}, {{616.02f, 782.25f}, 0.0f}, {{616.85f, 788.67f}, 0.0f},
					{{612.64f, 809.92f}, 0.0f}, {{602.8f, 807.36f}, 0.0f}, {{600.53f, 814.16f}, 0.0f}, {{594.17f, 814.6f}, 0.0f},
					{{590.17f, 807.2f}, 0.0f}, {{593.96f, 791.46f}, 0.0f}, {{591.39f, 789.27f}, 0.0f}, {{593.37f, 779.92f}, 0.0f},
					{{588.67f, 770.42f}, 0.0f}, {{589.88f, 763.88f}, 0.0f}, {{596.42f, 766.04f}, 0.0f}, {{609.74f, 756.77f}, 0.0f}
				}, {
					14, 15, 0, 0, 1, 2, 2, 3, 4, 5, 6, 7, 7, 8, 9,
					9, 10, 11, 11, 12, 13, 14, 0, 2, 2, 4, 5, 5, 7, 9,
					11, 13, 14, 14, 2, 5, 5, 9, 11, 11, 14, 5
				}, 48.233f},
				{{
					{{591.1f, 810.78f}, 0.0f}, {{589.77f, 813.17f}, 0.0f}, {{588.79f, 809.79f}, 0.0f}, {{588.98f, 809.37f}, 0.0f}
				}, {
					2, 3, 0, 0, 1, 2
				}, 48.233f},
				{{
					{{802.17f, 743.11f}, 0.0f}, {{800.6f, 735.52f}, 0.0f}, {{807.85f, 723.07f}, 0.0f}, {{809.69f, 727.31f}, 0.0f},
					{{814.73f, 725.19f}, 0.0f}, {{823.95f, 734.07f}, 0.0f}, {{824.85f, 756.77f}, 0.0f}, {{829.65f, 765.14f}, 0.0f},
					{{834.0f, 765.46f}, 0.0f}, {{836.38f, 772.38f}, 0.0f}, {{830.06f, 785.65f}, 0.0f}, {{823.56f, 789.59f}, 0.0f},
					{{825.24f, 793.95f}, 0.0f}, {{822.04f, 797.94f}, 0.0f}, {{817.94f, 796.79f}, 0.0f}, {{814.52f, 788.55f}, 0.0f},
					{{803.73f, 779.99f}, 0.0f}, {{806.39f, 779.89f}, 0.0f}, {{803.69f, 773.5f}, 0.0f}, {{805.7f, 766.57f}, 0.0f},
					{{804.64f, 754.21f}, 0.0f}, {{806.9f, 748.62f}, 0.0f}, {{806.73f, 744.91f}, 0.0f}
				}, {
					22, 0, 1, 1, 2, 3, 3, 4, 5, 7, 8, 9, 9, 10, 11,
					11, 12, 13, 13, 14, 15, 15, 16, 17, 17, 18, 19, 19, 20, 21,
					22, 1, 3, 3, 5, 6, 7, 9, 11, 11, 13, 15, 15, 17, 19,
					21, 22, 3, 6, 7, 11, 11, 15, 19, 19, 21, 3, 3, 6, 11,
					11, 19, 3
				}, 61.613f},
				{{
					{{598.55f, 1052.0f}, 0.0f}, {{592.94f, 1037.45f}, 0.0f}, {{606.36f, 1031.45f}, 0.0f}, {{614.02f, 1021.91f}, 0.0f},
					{{612.68f, 1004.64f}, 0.0f}, {{616.48f, 999.28f}, 0.0f}, {{644.12f, 982.27f}, 0.0f}, {{644.86f, 962.92f}, 0.0f},
					{{661.28f, 971.7f}, 0.0f}, {{671.46f, 973.46f}, 0.0f}, {{682.97f, 970.88f}, 0.0f}, {{723.84f, 984.45f}, 0.0f},
					{{735.52f, 1008.7f}, 0.0f}, {{782.62f, 1020.27f}, 0.0f}, {{811.95f, 1035.72f}, 0.0f}, {{824.8f, 1029.42f}, 0.0f},
					{{832.99f, 1016.93f}, 0.0f}, {{827.74f, 995.68f}, 0.0f}, {{829.62f, 988.23f}, 0.0f}, {{836.53f, 979.64f}, 0.0f},
					{{850.93f, 969.91f}, 0.0f}, {{863.0f, 964.88f}, 0.0f}, {{874.89f, 964.35f}, 0.0f}, {{894.98f, 970.05f}, 0.0f},
					{{895.97f, 977.24f}, 0.0f}, {{900.13f, 979.81f}, 0.0f}, {{936.88f, 982.3f}, 0.0f}, {{942.06f, 989.27f}, 0.0f},
					{{936.44f, 998.1f}, 0.0f}, {{940.61f, 1014.29f}, 0.0f}, {{936.17f, 1026.96f}, 0.0f}, {{945.06f, 1051.81f}, 0.0f},
					{{945.08f, 1052.0f}, 0.0f}
				}, {
					31, 32, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
					12, 13, 14, 16, 17, 18, 18, 19, 20, 20, 21, 22, 22, 23, 24,
					25, 26, 27, 28, 29, 30, 30, 31, 0, 0, 2, 3, 3, 5, 6,
					6, 8, 9, 9, 11, 12, 16, 18, 20, 20, 22, 24, 25, 27, 28,
					0, 3, 6, 6, 9, 12, 16, 20, 24, 25, 28, 30, 0, 6, 12,
					15, 16, 24, 24, 25, 30, 0, 12, 14, 15, 24, 30, 30, 0, 14,
					14, 15, 30
				}, 40.71f}
			};
			return bEurope ? Europe : EastAsia;
		}

		static const TArray<FPhase>& GetPhases(bool bEurope)
		{
			static const TArray<FPhase> EastAsia =
			{
				{
					0.0f, 0.72f, 5.7f, FText::AsCultureInvariant(TEXT("1937.07.07")), LOCTEXT("HistoryNorthChina", "七七事变"), LOCTEXT("HistoryNorthChinaDetail", "中国全面抗战由此展开。"), FColor(237, 133, 108),
					{
						{0.78f, 2.54f, {
							{{1214.98f, 290.1f}, 0.0f}, {{1208.72f, 301.63f}, 13.12f}, {{1203.14f, 316.06f}, 28.59f},
							{{1187.1f, 328.74f}, 49.04f}, {{1177.69f, 337.29f}, 61.75f}
						}},
						{0.86f, 4.88f, {
							{{1230.91f, 309.36f}, 0.0f}, {{1227.15f, 318.52f}, 9.9f}, {{1224.2f, 330.43f}, 22.18f},
							{{1215.13f, 352.27f}, 45.82f}, {{1230.68f, 371.95f}, 70.9f}
						}}
					},
					{
						{{
							{{1200.13f, 281.01f}, 0.0f}, {{1221.49f, 279.75f}, 0.01f}, {{1239.98f, 274.05f}, 0.07f},
							{{1257.26f, 285.15f}, 0.21f}, {{1243.17f, 309.82f}, 0.33f}, {{1238.04f, 325.1f}, 0.47f},
							{{1229.54f, 337.15f}, 0.58f}, {{1236.76f, 354.15f}, 0.75f}, {{1239.11f, 375.04f}, 0.96f},
							{{1229.22f, 380.3f}, 1.0f}, {{1220.08f, 371.37f}, 0.9f}, {{1211.77f, 357.86f}, 0.76f},
							{{1211.22f, 346.01f}, 0.65f}, {{1203.92f, 338.26f}, 0.56f}, {{1174.85f, 343.33f}, 0.58f},
							{{1171.32f, 332.71f}, 0.47f}, {{1184.52f, 322.68f}, 0.39f}, {{1193.82f, 309.8f}, 0.27f},
							{{1203.98f, 298.14f}, 0.17f}
						}, {
							18, 0, 1, 1, 2, 3, 4, 5, 6, 6, 7, 8, 8,
							9, 10, 10, 11, 12, 13, 14, 15, 16, 17, 18, 18, 1,
							3, 6, 8, 10, 13, 15, 16, 16, 18, 3, 6, 10, 12,
							13, 16, 3, 4, 6, 12, 12, 13, 3, 3, 4, 12
						}}
					},
					{{1211.25f, 291.53f}, {1214.98f, 290.1f}, {1230.91f, 309.36f}, {1177.69f, 337.29f}, {1230.68f, 371.95f}}
				},
				{
					1.39f, 2.81f, 3.95f, FText::AsCultureInvariant(TEXT("1937.08.13")), LOCTEXT("HistoryNanjing", "淞沪会战与南京沦陷"), LOCTEXT("HistoryNanjingDetail", "战事由上海延伸至南京。"), FColor(237, 133, 108),
					{
						{0.0f, 0.42f, {
							{{1343.63f, 502.25f}, 0.0f}, {{1336.58f, 500.42f}, 7.29f}, {{1327.75f, 504.99f}, 17.23f}
						}},
						{2.97f, 1.02f, {
							{{1327.75f, 504.99f}, 0.0f}, {{1316.06f, 505.38f}, 11.7f}, {{1302.78f, 504.27f}, 25.02f},
							{{1294.05f, 493.06f}, 39.23f}, {{1282.22f, 482.95f}, 54.79f}, {{1269.06f, 486.71f}, 68.49f}
						}},
						{2.74f, 1.25f, {
							{{1328.31f, 522.4f}, 0.0f}, {{1325.44f, 518.01f}, 5.24f}, {{1312.38f, 513.91f}, 18.94f},
							{{1298.03f, 509.29f}, 34.01f}, {{1278.28f, 503.29f}, 54.65f}, {{1269.06f, 486.71f}, 73.62f}
						}}
					},
					{
						{{
							{{1327.74f, 501.2f}, 0.12f}, {{1333.69f, 502.87f}, 0.04f}, {{1335.15f, 512.65f}, 0.0f},
							{{1323.75f, 518.86f}, 0.14f}, {{1316.86f, 524.79f}, 0.22f}, {{1299.78f, 533.45f}, 0.44f},
							{{1290.53f, 521.99f}, 0.58f}, {{1287.54f, 512.77f}, 0.63f}, {{1262.21f, 494.5f}, 1.0f},
							{{1265.24f, 481.79f}, 0.98f}, {{1280.05f, 476.72f}, 0.79f}, {{1295.17f, 484.42f}, 0.58f},
							{{1314.9f, 487.75f}, 0.31f}, {{1326.46f, 497.73f}, 0.14f}
						}, {
							12, 13, 0, 0, 1, 2, 3, 4, 5, 5, 6, 7, 7,
							8, 9, 9, 10, 11, 11, 12, 0, 0, 2, 3, 3, 5,
							7, 7, 9, 11, 11, 0, 3, 3, 7, 11
						}}
					},
					{{1327.75f, 504.99f}, {1269.06f, 486.71f}}
				},
				{
					11.37f, 0.24f, 4.36f, FText::AsCultureInvariant(TEXT("1938.06.12")), LOCTEXT("HistoryWuhan", "日军沿长江进攻武汉"), LOCTEXT("HistoryWuhanDetail", "日军沿长江向武汉推进。"), FColor(237, 133, 108),
					{
						{0.0f, 4.4f, {
							{{1269.06f, 486.71f}, 0.0f}, {{1260.61f, 505.4f}, 20.51f}, {{1232.42f, 525.99f}, 55.41f},
							{{1211.02f, 546.44f}, 85.01f}, {{1195.41f, 544.27f}, 100.78f}, {{1184.88f, 533.45f}, 115.88f},
							{{1172.24f, 525.09f}, 131.03f}
						}},
						{0.36f, 4.04f, {
							{{1235.49f, 493.67f}, 0.0f}, {{1220.02f, 495.44f}, 15.57f}, {{1201.96f, 500.15f}, 34.24f},
							{{1185.12f, 508.5f}, 53.04f}, {{1176.85f, 519.07f}, 66.45f}, {{1180.24f, 517.09f}, 70.38f}
						}}
					},
					{
						{{
							{{1266.82f, 484.01f}, 0.0f}, {{1267.22f, 496.11f}, 0.01f}, {{1253.39f, 510.64f}, 0.15f},
							{{1248.89f, 521.35f}, 0.21f}, {{1234.32f, 533.77f}, 0.35f}, {{1214.38f, 551.45f}, 0.55f},
							{{1201.38f, 552.56f}, 0.67f}, {{1186.18f, 548.31f}, 0.8f}, {{1178.52f, 536.2f}, 0.85f},
							{{1161.68f, 534.83f}, 1.0f}, {{1161.85f, 518.2f}, 0.98f}, {{1172.77f, 508.96f}, 0.87f},
							{{1190.74f, 499.68f}, 0.7f}, {{1205.54f, 489.54f}, 0.55f}, {{1221.22f, 489.37f}, 0.41f},
							{{1235.51f, 484.34f}, 0.28f}, {{1249.62f, 490.82f}, 0.16f}
						}, {
							16, 0, 1, 2, 3, 4, 4, 5, 6, 6, 7, 8, 8,
							9, 10, 10, 11, 12, 12, 13, 14, 14, 15, 16, 16, 1,
							2, 2, 4, 6, 6, 8, 10, 10, 12, 14, 14, 16, 2,
							2, 6, 10, 10, 14, 2
						}}
					},
					{{1232.42f, 525.99f}, {1211.02f, 546.44f}, {1172.24f, 525.09f}}
				},
				{
					15.645f, 0.1f, 0.65f, FText::AsCultureInvariant(TEXT("1938.10.21")), LOCTEXT("HistoryGuangzhouOccupied", "广州失陷"), LOCTEXT("HistoryGuangzhouOccupiedDetail", "日军由大亚湾登陆，夺取广州。"), FColor(237, 133, 108),
					{
						{0.0f, 0.64f, {
							{{1177.43f, 723.3f}, 0.0f}, {{1173.5f, 713.97f}, 10.13f}, {{1160.88f, 714.63f}, 22.75f},
							{{1146.9f, 712.71f}, 36.87f}
						}}
					},
					{
						{{
							{{1141.43f, 704.07f}, 1.0f}, {{1155.85f, 704.51f}, 0.67f}, {{1174.69f, 707.68f}, 0.23f}, {{1181.66f, 717.02f}, 0.0f},
							{{1176.03f, 724.05f}, 0.07f}, {{1155.91f, 722.14f}, 0.54f}, {{1145.21f, 716.71f}, 0.82f}
						}, {
							5, 6, 0, 0, 1, 2, 2, 3, 4, 4, 5, 0, 0, 2, 4
						}}
					},
					{{1146.9f, 712.71f}}
				},
				{
					19.321f, 0.1f, 0.65f, FText::AsCultureInvariant(TEXT("1939.02.10")), LOCTEXT("HistoryHainanOccupied", "日军登陆海南"), LOCTEXT("HistoryHainanOccupiedDetail", "日军从海口登陆，控制海南岛要地。"), FColor(237, 133, 108),
					{
						{0.0f, 0.64f, {
							{{1072.04f, 776.21f}, 0.0f}, {{1075.8f, 785.18f}, 9.72f}, {{1075.92f, 788.96f}, 13.5f},
							{{1071.46f, 807.69f}, 32.76f}
						}}
					},
					{
						{{
							{{1034.47f, 806.58f}, 0.42f}, {{1046.89f, 791.03f}, 0.06f}, {{1057.96f, 789.51f}, 0.03f}, {{1075.68f, 788.7f}, 0.0f},
							{{1083.51f, 790.74f}, 0.04f}, {{1092.62f, 798.85f}, 0.22f}, {{1081.02f, 817.61f}, 0.65f}, {{1070.21f, 831.33f}, 0.96f},
							{{1054.42f, 832.97f}, 1.0f}, {{1039.14f, 827.24f}, 0.88f}
						}, {
							8, 9, 0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 6, 7, 8,
							8, 0, 2, 2, 4, 6, 6, 8, 2
						}}
					},
					{{1075.92f, 788.96f}}
				},
				{
					20.839f, 0.1f, 0.65f, FText::AsCultureInvariant(TEXT("1939.03.27")), LOCTEXT("HistoryNanchangOccupied", "南昌失陷"), LOCTEXT("HistoryNanchangOccupiedDetail", "日军沿赣北交通线打到南昌。"), FColor(237, 133, 108),
					{
						{0.0f, 0.64f, {
							{{1209.49f, 547.21f}, 0.0f}, {{1205.59f, 555.81f}, 9.44f}, {{1204.11f, 565.14f}, 18.89f},
							{{1206.6f, 572.93f}, 27.07f}
						}}
					},
					{
						{{
							{{1201.58f, 547.77f}, 0.0f}, {{1210.39f, 549.47f}, 0.02f}, {{1212.48f, 560.79f}, 0.39f}, {{1211.52f, 576.42f}, 0.91f},
							{{1202.63f, 577.99f}, 1.0f}, {{1199.25f, 567.18f}, 0.65f}
						}, {
							4, 5, 0, 0, 1, 2, 2, 3, 4, 4, 0, 2
						}}
					},
					{{1206.6f, 572.93f}}
				},
				{
					26.533f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1939.09.17")), LOCTEXT("HistoryChangshaDefense", "第一次长沙会战"), LOCTEXT("HistoryChangshaDefenseDetail", "中国军队在湘北阻击日军，守住长沙。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1141.54f, 584.18f}, 0.0f}, {{1151.87f, 579.56f}, 11.31f}, {{1153.58f, 567.99f}, 23.01f},
							{{1146.61f, 559.57f}, 33.93f}
						}}
					},
					{},
					{{1141.54f, 584.18f}}
				},
				{
					35.367f, 0.1f, 1.105f, FText::AsCultureInvariant(TEXT("1940.06.12")), LOCTEXT("HistoryYichangOccupied", "宜昌失陷"), LOCTEXT("HistoryYichangOccupiedDetail", "日军沿长江西进，夺取鄂西门户。"), FColor(237, 133, 108),
					{
						{0.0f, 1.105f, {
							{{1172.24f, 525.09f}, 0.0f}, {{1153.64f, 530.45f}, 19.36f}, {{1127.62f, 530.97f}, 45.38f},
							{{1106.73f, 521.05f}, 68.51f}
						}}
					},
					{
						{{
							{{1165.97f, 518.99f}, 0.01f}, {{1152.02f, 521.1f}, 0.22f}, {{1130.45f, 522.21f}, 0.54f}, {{1102.19f, 513.83f}, 0.97f},
							{{1099.65f, 524.08f}, 1.0f}, {{1112.07f, 531.81f}, 0.81f}, {{1132.76f, 535.87f}, 0.49f}, {{1156.87f, 534.52f}, 0.13f},
							{{1166.09f, 530.59f}, 0.0f}
						}, {
							1, 0, 8, 8, 7, 6, 6, 5, 4, 4, 3, 2, 2, 1, 8,
							8, 6, 4, 4, 2, 8
						}}
					},
					{{1106.73f, 521.05f}}
				},
				{
					37.613f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1940.08.20")), LOCTEXT("HistoryHundredRegiments", "百团大战"), LOCTEXT("HistoryHundredRegimentsDetail", "八路军在华北袭击日军交通线与据点。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1148.4f, 361.18f}, 0.0f}, {{1152.23f, 350.64f}, 11.21f}, {{1159.01f, 341.66f}, 22.46f}
						}},
						{0.11f, 0.64f, {
							{{1167.74f, 311.99f}, 0.0f}, {{1170.19f, 325.38f}, 13.62f}, {{1170.49f, 336.99f}, 25.23f},
							{{1163.46f, 338.94f}, 32.52f}
						}}
					},
					{},
					{{1159.01f, 341.66f}}
				},
				{
					44.452f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1941.03.15")), LOCTEXT("HistoryShanggao", "上高会战"), LOCTEXT("HistoryShanggaoDetail", "中国军队在赣西击退日军进攻。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1181.25f, 586.34f}, 0.0f}, {{1193.75f, 585.84f}, 12.51f}, {{1195.74f, 579.79f}, 18.88f}
						}},
						{0.11f, 0.64f, {
							{{1185.06f, 574.01f}, 0.0f}, {{1186.61f, 581.56f}, 7.72f}, {{1189.51f, 584.84f}, 12.09f}
						}}
					},
					{},
					{{1185.72f, 584.59f}}
				},
				{
					50.567f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1941.09.18")), LOCTEXT("HistorySecondChangsha", "第二次长沙会战"), LOCTEXT("HistorySecondChangshaDetail", "双方在湘北交战，日军随后撤回。"), FColor(237, 133, 108),
					{
						{0.0f, 0.64f, {
							{{1146.24f, 555.54f}, 0.0f}, {{1154.03f, 567.49f}, 14.27f}, {{1151.66f, 578.29f}, 25.33f},
							{{1141.54f, 584.18f}, 37.04f}
						}}
					},
					{},
					{{1141.54f, 584.18f}}
				},
				{
					53.226f, 0.1f, 1.11f, FText::AsCultureInvariant(TEXT("1941.12.08")), LOCTEXT("HistoryPacificWarHongKong", "太平洋战争爆发"), LOCTEXT("HistoryPacificWarHongKongDetail", "日军进攻香港及菲律宾，战事扩大。"), FColor(237, 133, 108),
					{
						{0.0f, 1.0f, {
							{{1165.25f, 724.74f}, 0.0f}, {{1168.02f, 730.55f}, 6.44f}, {{1168.0f, 734.32f}, 10.21f}
						}},
						{0.11f, 1.0f, {
							{{1315.88f, 777.71f}, 0.0f}, {{1317.58f, 850.74f}, 73.05f}, {{1318.16f, 889.27f}, 111.59f},
							{{1335.67f, 924.32f}, 150.77f}
						}}
					},
					{
						{{
							{{1161.95f, 727.73f}, 0.0f}, {{1172.03f, 727.55f}, 0.26f}, {{1172.7f, 734.35f}, 0.93f}, {{1167.52f, 736.58f}, 1.0f},
							{{1163.07f, 734.54f}, 0.68f}
						}, {
							3, 4, 0, 0, 1, 2, 2, 3, 0
						}}
					},
					{{1168.0f, 734.32f}}
				},
				{
					57.933f, 0.1f, 0.793f, FText::AsCultureInvariant(TEXT("1942.04.29")), LOCTEXT("HistoryBurmaRoadCut", "滇缅公路被切断"), LOCTEXT("HistoryBurmaRoadCutDetail", "日军夺取腊戍。中国远征军在缅甸作战。"), FColor(237, 133, 108),
					{
						{0.0f, 0.793f, {
							{{743.78f, 707.99f}, 0.0f}, {{761.0f, 709.06f}, 17.25f}, {{777.1f, 693.14f}, 39.89f},
							{{785.6f, 689.47f}, 49.15f}
						}}
					},
					{
						{{
							{{749.88f, 642.81f}, 0.67f}, {{768.71f, 656.34f}, 0.78f}, {{785.08f, 673.71f}, 0.85f}, {{803.71f, 674.79f}, 1.0f},
							{{801.55f, 691.95f}, 0.92f}, {{805.05f, 705.77f}, 0.9f}, {{772.53f, 726.44f}, 0.55f}, {{751.36f, 755.03f}, 0.27f},
							{{734.28f, 765.63f}, 0.09f}, {{714.79f, 747.35f}, 0.0f}, {{719.79f, 717.37f}, 0.15f}, {{736.18f, 691.29f}, 0.38f}
						}, {
							11, 0, 1, 2, 3, 4, 4, 5, 6, 6, 7, 8, 8, 9, 10,
							10, 11, 1, 1, 2, 4, 4, 6, 8, 8, 10, 1, 1, 4, 8
						}, 90.871f}
					},
					{{785.6f, 689.47f}}
				},
				{
					58.548f, 0.1f, 2.31f, FText::AsCultureInvariant(TEXT("1942.05.18")), LOCTEXT("HistoryZhejiangJiangxi", "浙赣会战"), LOCTEXT("HistoryZhejiangJiangxiDetail", "日军沿浙赣铁路推进，中国军队阻击。"), FColor(237, 133, 108),
					{
						{0.0f, 2.2f, {
							{{1300.33f, 531.15f}, 0.0f}, {{1289.46f, 538.43f}, 13.08f}, {{1290.37f, 561.11f}, 35.77f},
							{{1273.24f, 565.27f}, 53.4f}
						}},
						{0.11f, 2.2f, {
							{{1206.6f, 572.93f}, 0.0f}, {{1217.62f, 584.16f}, 15.73f}, {{1253.62f, 578.45f}, 52.19f}
						}}
					},
					{
						{{
							{{1296.62f, 536.37f}, 0.0f}, {{1295.19f, 554.6f}, 0.17f}, {{1281.43f, 564.98f}, 0.35f}, {{1262.2f, 574.69f}, 0.57f},
							{{1243.53f, 585.5f}, 0.79f}, {{1217.23f, 589.2f}, 1.0f}, {{1215.8f, 581.41f}, 0.94f}, {{1238.83f, 573.5f}, 0.72f},
							{{1261.03f, 564.64f}, 0.49f}, {{1278.15f, 559.8f}, 0.33f}, {{1289.87f, 543.21f}, 0.11f}
						}, {
							9, 10, 0, 0, 1, 2, 3, 4, 5, 5, 6, 7, 7, 8, 9,
							9, 0, 2, 2, 3, 5, 5, 7, 9, 9, 2, 5
						}, 62.0f}
					},
					{{1273.24f, 565.27f}}
				},
				{
					70.129f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1943.05.05")), LOCTEXT("HistoryWesternHubei", "鄂西会战"), LOCTEXT("HistoryWesternHubeiDetail", "中国军队在宜昌以西阻击日军。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1096.77f, 519.44f}, 0.0f}, {{1102.21f, 519.63f}, 5.44f}, {{1106.51f, 521.29f}, 10.05f}
						}},
						{0.11f, 0.64f, {
							{{1103.5f, 532.79f}, 0.0f}, {{1108.09f, 526.39f}, 7.88f}, {{1106.51f, 521.29f}, 13.21f}
						}}
					},
					{},
					{{1102.21f, 519.63f}}
				},
				{
					76.033f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1943.11.02")), LOCTEXT("HistoryChangde", "常德会战"), LOCTEXT("HistoryChangdeDetail", "守军坚守常德，援军反攻并收复城区。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1108.22f, 578.84f}, 0.0f}, {{1111.11f, 571.36f}, 8.02f}, {{1114.23f, 563.39f}, 16.58f}
						}},
						{0.11f, 0.64f, {
							{{1126.59f, 564.97f}, 0.0f}, {{1118.62f, 564.77f}, 7.97f}, {{1114.23f, 563.39f}, 12.58f}
						}}
					},
					{},
					{{1114.23f, 563.39f}}
				},
				{
					81.6f, 0.1f, 1.26f, FText::AsCultureInvariant(TEXT("1944.04.19")), LOCTEXT("HistoryIchiGoHenan", "豫湘桂战役开始"), LOCTEXT("HistoryIchiGoHenanDetail", "日军进攻河南，夺取铁路沿线要地。"), FColor(237, 133, 108),
					{
						{0.0f, 1.15f, {
							{{1167.21f, 406.33f}, 0.0f}, {{1158.96f, 420.11f}, 16.06f}, {{1163.34f, 438.56f}, 35.03f},
							{{1166.8f, 450.19f}, 47.17f}
						}},
						{0.11f, 1.15f, {
							{{1158.96f, 420.11f}, 0.0f}, {{1146.25f, 419.91f}, 12.71f}, {{1134.3f, 422.94f}, 25.04f}
						}}
					},
					{
						{{
							{{1151.41f, 410.16f}, 0.04f}, {{1169.07f, 407.6f}, 0.0f}, {{1171.26f, 418.71f}, 0.16f}, {{1172.62f, 433.35f}, 0.38f},
							{{1173.99f, 448.73f}, 0.61f}, {{1172.59f, 469.4f}, 0.92f}, {{1163.59f, 474.87f}, 1.0f}, {{1157.85f, 456.9f}, 0.73f},
							{{1155.8f, 436.96f}, 0.44f}, {{1129.54f, 429.39f}, 0.33f}, {{1128.12f, 419.76f}, 0.19f}, {{1150.91f, 415.45f}, 0.12f}
						}, {
							11, 0, 1, 1, 2, 3, 3, 4, 5, 5, 6, 7, 8, 9, 10,
							11, 1, 3, 3, 5, 7, 8, 10, 11, 3, 7, 8, 8, 11, 3
						}}
					},
					{{1158.96f, 420.11f}}
				},
				{
					82.323f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1944.05.11")), LOCTEXT("HistoryWesternYunnan", "中国远征军反攻滇西"), LOCTEXT("HistoryWesternYunnanDetail", "远征军渡过怒江，沿滇缅通道反攻。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{825.0f, 638.93f}, 0.0f}, {{817.49f, 639.71f}, 7.55f}, {{809.43f, 639.37f}, 15.62f}
						}},
						{0.11f, 0.64f, {
							{{824.13f, 649.58f}, 0.0f}, {{820.86f, 646.07f}, 4.8f}, {{812.81f, 645.49f}, 12.87f}
						}}
					},
					{},
					{{809.43f, 639.37f}}
				},
				{
					83.567f, 0.1f, 2.61f, FText::AsCultureInvariant(TEXT("1944.06.18")), LOCTEXT("HistoryChangshaHengyang", "日军沿粤汉铁路南下"), LOCTEXT("HistoryChangshaHengyangDetail", "长沙失守，衡阳坚守四十余天。"), FColor(237, 133, 108),
					{
						{0.0f, 2.5f, {
							{{1146.24f, 555.54f}, 0.0f}, {{1141.54f, 584.18f}, 29.03f}, {{1132.21f, 593.07f}, 41.92f},
							{{1132.61f, 617.52f}, 66.37f}
						}},
						{0.11f, 2.5f, {
							{{1152.36f, 593.17f}, 0.0f}, {{1145.2f, 606.92f}, 15.5f}, {{1132.61f, 617.52f}, 31.96f}
						}}
					},
					{
						{{
							{{1136.81f, 552.59f}, 0.01f}, {{1155.29f, 555.16f}, 0.0f}, {{1155.34f, 568.77f}, 0.11f}, {{1158.23f, 588.7f}, 0.28f},
							{{1147.2f, 593.85f}, 0.34f}, {{1146.11f, 606.43f}, 0.45f}, {{1150.63f, 621.35f}, 0.57f}, {{1157.41f, 643.6f}, 0.74f},
							{{1164.29f, 666.58f}, 0.92f}, {{1160.54f, 674.86f}, 1.0f}, {{1150.45f, 670.96f}, 0.99f}, {{1134.62f, 642.75f}, 0.78f},
							{{1126.69f, 619.91f}, 0.6f}, {{1122.45f, 598.39f}, 0.43f}, {{1128.03f, 579.62f}, 0.26f}
						}, {
							13, 14, 0, 0, 1, 2, 2, 3, 4, 6, 7, 8, 8, 9, 10,
							10, 11, 12, 12, 13, 0, 0, 2, 4, 5, 6, 8, 8, 10, 12,
							12, 0, 4, 5, 8, 12, 12, 4, 5
						}}
					},
					{{1132.61f, 617.52f}}
				},
				{
					87.613f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1944.10.20")), LOCTEXT("HistoryLeyteLanding", "盟军登陆莱特岛"), LOCTEXT("HistoryLeyteLandingDetail", "盟军重返菲律宾，逐步夺回岛屿。"), FColor(113, 195, 227),
					{
						{0.0f, 0.9f, {
							{{1475.91f, 1023.71f}, 0.0f}, {{1449.48f, 1014.84f}, 27.88f}, {{1440.21f, 1002.86f}, 43.03f},
							{{1431.59f, 1012.31f}, 55.82f}
						}}
					},
					{},
					{{1440.21f, 1002.86f}}
				},
				{
					88.3f, 0.1f, 1.35f, FText::AsCultureInvariant(TEXT("1944.11.10")), LOCTEXT("HistoryGuilinLiuzhou", "桂林和柳州失陷"), LOCTEXT("HistoryGuilinLiuzhouDetail", "日军沿湘桂铁路南下，扩张华南控制区。"), FColor(237, 133, 108),
					{
						{0.0f, 1.35f, {
							{{1132.61f, 617.52f}, 0.0f}, {{1110.61f, 628.57f}, 24.62f}, {{1079.58f, 657.01f}, 66.72f},
							{{1058.61f, 680.08f}, 97.89f}, {{1031.31f, 716.57f}, 143.46f}
						}}
					},
					{
						{{
							{{1130.64f, 614.45f}, 0.0f}, {{1136.3f, 625.65f}, 0.02f}, {{1122.74f, 634.18f}, 0.13f}, {{1108.07f, 646.39f}, 0.25f},
							{{1094.21f, 658.3f}, 0.37f}, {{1091.38f, 667.78f}, 0.43f}, {{1078.89f, 675.64f}, 0.52f}, {{1070.89f, 685.41f}, 0.6f},
							{{1058.2f, 695.2f}, 0.71f}, {{1054.85f, 708.16f}, 0.78f}, {{1040.89f, 722.12f}, 0.91f}, {{1036.16f, 727.68f}, 0.96f},
							{{1023.88f, 724.24f}, 1.0f}, {{1023.53f, 713.11f}, 0.95f}, {{1034.83f, 702.12f}, 0.85f}, {{1044.85f, 692.29f}, 0.76f},
							{{1047.16f, 677.76f}, 0.68f}, {{1073.11f, 664.06f}, 0.5f}, {{1076.61f, 650.84f}, 0.42f}, {{1096.17f, 639.97f}, 0.28f},
							{{1107.61f, 622.43f}, 0.14f}
						}, {
							19, 20, 0, 0, 1, 2, 4, 5, 6, 6, 7, 8, 8, 9, 10,
							10, 11, 12, 12, 13, 14, 15, 16, 17, 17, 18, 19, 19, 0, 2,
							4, 6, 8, 8, 10, 12, 12, 14, 15, 17, 19, 2, 4, 8, 12,
							12, 15, 17, 17, 2, 3, 4, 12, 17, 17, 3, 4
						}, 94.839f}
					},
					{{1079.58f, 657.01f}}
				},
				{
					90.871f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.01.28")), LOCTEXT("HistoryBurmaRouteReopened", "中印公路接通"), LOCTEXT("HistoryBurmaRouteReopenedDetail", "中美部队在缅北会师，陆路补给恢复。"), FColor(113, 195, 227),
					{
						{0.0f, 1.106f, {
							{{785.9f, 626.72f}, 0.0f}, {{771.97f, 658.13f}, 34.36f}, {{779.21f, 677.23f}, 54.79f},
							{{785.6f, 689.47f}, 68.6f}
						}},
						{0.11f, 0.692f, {
							{{809.79f, 654.57f}, 0.0f}, {{801.58f, 663.97f}, 12.47f}, {{794.56f, 671.2f}, 22.56f},
							{{785.6f, 689.47f}, 42.9f}
						}}
					},
					{},
					{{785.6f, 689.47f}}
				},
				{
					93.0f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.04.01")), LOCTEXT("HistoryOkinawa", "冲绳战役"), LOCTEXT("HistoryOkinawaDetail", "美军登陆冲绳，至六月控制全岛。"), FColor(113, 195, 227),
					{
						{0.0f, 2.6f, {
							{{1464.97f, 620.66f}, 0.0f}, {{1475.19f, 620.09f}, 10.24f}, {{1475.88f, 615.68f}, 14.7f}
						}}
					},
					{},
					{{1475.19f, 620.09f}}
				},
				{
					93.267f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.04.09")), LOCTEXT("HistoryWestHunan", "湘西会战"), LOCTEXT("HistoryWestHunanDetail", "中国军队在雪峰山阻击日军，随后反攻。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1070.43f, 601.89f}, 0.0f}, {{1078.59f, 606.02f}, 9.15f}, {{1092.84f, 610.86f}, 24.19f},
							{{1103.56f, 614.24f}, 35.43f}
						}},
						{0.11f, 0.64f, {
							{{1080.68f, 587.44f}, 0.0f}, {{1090.86f, 590.61f}, 10.66f}, {{1098.78f, 601.48f}, 24.11f}
						}}
					},
					{},
					{{1070.43f, 601.89f}}
				},
				{
					94.839f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.05.27")), LOCTEXT("HistoryNanningRecovered", "中国军队收复南宁"), LOCTEXT("HistoryNanningRecoveredDetail", "日军收缩华南战线，中国军队向广西反攻。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1017.53f, 715.79f}, 0.0f}, {{1024.55f, 715.94f}, 7.02f}, {{1031.31f, 716.57f}, 13.81f}
						}},
						{0.11f, 0.64f, {
							{{1039.11f, 705.37f}, 0.0f}, {{1047.37f, 698.22f}, 10.93f}, {{1058.61f, 680.08f}, 32.27f}
						}}
					},
					{},
					{{1031.31f, 716.57f}}
				},
				{
					97.258f, 0.1f, 0.705f, FText::AsCultureInvariant(TEXT("1945.08.09")), LOCTEXT("HistoryManchuriaOffensive", "苏军进入中国东北"), LOCTEXT("HistoryManchuriaOffensiveDetail", "苏军多路推进，关东军防线瓦解。"), FColor(113, 195, 227),
					{
						{0.0f, 0.65f, {
							{{1228.51f, 43.86f}, 0.0f}, {{1267.78f, 53.26f}, 40.38f}, {{1343.33f, 95.34f}, 126.86f},
							{{1395.22f, 130.42f}, 189.49f}
						}},
						{0.11f, 0.595f, {
							{{1515.04f, 152.75f}, 0.0f}, {{1466.45f, 150.39f}, 48.65f}, {{1452.93f, 153.49f}, 62.52f},
							{{1395.22f, 130.42f}, 124.67f}
						}},
						{0.22f, 0.485f, {
							{{1394.7f, 32.92f}, 0.0f}, {{1393.72f, 78.66f}, 45.75f}, {{1395.22f, 130.42f}, 97.53f}
						}}
					},
					{
						{{
							{{1404.43f, 327.69f}, 0.0f}, {{1429.25f, 324.47f}, 0.21f}, {{1454.42f, 320.91f}, 0.42f}, {{1461.77f, 330.2f}, 0.53f},
							{{1482.59f, 368.97f}, 0.9f}, {{1485.18f, 379.9f}, 0.98f}, {{1480.58f, 393.34f}, 1.0f}, {{1463.62f, 401.39f}, 0.88f},
							{{1450.54f, 411.13f}, 0.81f}, {{1428.57f, 417.66f}, 0.64f}, {{1422.71f, 406.3f}, 0.54f}, {{1424.87f, 390.02f}, 0.48f},
							{{1423.01f, 366.25f}, 0.35f}, {{1417.33f, 338.06f}, 0.17f}
						}, {
							13, 0, 1, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7, 8, 9,
							9, 10, 11, 12, 13, 1, 1, 3, 5, 5, 7, 9, 9, 11, 12,
							12, 1, 5, 5, 9, 12
						}}
					},
					{{1395.22f, 130.42f}}
				},
				{
					98.033f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.09.02")), LOCTEXT("HistoryJapaneseSurrender", "日本签署投降书"), LOCTEXT("HistoryJapaneseSurrenderDetail", "日本在东京湾签署投降书，第二次世界大战结束。"), FColor(113, 195, 227),
					{},
					{},
					{{1695.15f, 346.14f}}
				}
			};
			static const TArray<FPhase> Europe =
			{
				{
					0.0f, 0.15f, 0.84f, FText::AsCultureInvariant(TEXT("1939.09.01")), LOCTEXT("HistoryPoland", "德国入侵波兰"), LOCTEXT("HistoryPolandDetail", "德国入侵波兰，欧洲战争爆发。"), FColor(237, 133, 108),
					{
						{0.02f, 0.75f, {
							{{798.7f, 450.73f}, 0.0f}, {{802.17f, 458.6f}, 8.6f}, {{806.14f, 468.45f}, 19.22f},
							{{813.25f, 479.83f}, 32.63f}
						}},
						{0.06f, 0.82f, {
							{{767.9f, 510.97f}, 0.0f}, {{777.24f, 503.21f}, 12.14f}, {{789.92f, 492.89f}, 28.49f},
							{{801.74f, 486.54f}, 41.91f}, {{813.25f, 479.83f}, 55.23f}
						}}
					},
					{
						{{
							{{761.82f, 420.83f}, 0.14f}, {{774.53f, 428.11f}, 0.24f}, {{784.67f, 438.96f}, 0.33f},
							{{808.74f, 454.8f}, 0.53f}, {{833.01f, 445.98f}, 0.7f}, {{842.89f, 452.82f}, 0.78f},
							{{854.49f, 479.54f}, 0.9f}, {{856.02f, 503.33f}, 0.94f}, {{862.89f, 513.74f}, 1.0f},
							{{848.57f, 523.27f}, 0.91f}, {{848.05f, 536.81f}, 0.92f}, {{838.47f, 556.85f}, 0.87f},
							{{806.33f, 558.74f}, 0.64f}, {{792.78f, 548.72f}, 0.53f}, {{780.21f, 544.08f}, 0.43f},
							{{775.16f, 533.94f}, 0.38f}, {{773.92f, 517.29f}, 0.35f}, {{760.17f, 503.92f}, 0.23f},
							{{742.35f, 498.58f}, 0.09f}, {{734.36f, 488.84f}, 0.02f}, {{733.29f, 477.47f}, 0.0f},
							{{737.72f, 465.01f}, 0.02f}, {{748.98f, 457.19f}, 0.09f}, {{755.01f, 446.39f}, 0.12f},
							{{760.62f, 435.81f}, 0.15f}
						}, {
							24, 0, 1, 3, 4, 5, 5, 6, 7, 7, 8, 9, 9,
							10, 11, 11, 12, 13, 13, 14, 15, 17, 18, 19, 19, 20,
							21, 23, 24, 1, 3, 5, 7, 9, 11, 13, 13, 15, 16,
							17, 19, 21, 22, 23, 1, 2, 3, 7, 7, 9, 13, 16,
							17, 21, 22, 1, 2, 2, 7, 13, 16, 21, 22, 22, 2,
							13, 13, 16, 22
						}, 64.516f}
					},
					{{813.25f, 479.83f}}
				},
				{
					7.267f, 0.1f, 2.42f, FText::AsCultureInvariant(TEXT("1940.04.09")), LOCTEXT("HistoryWeserubung", "德国进攻丹麦和挪威"), LOCTEXT("HistoryWeserubungDetail", "德军控制丹麦，沿挪威海岸登陆。"), FColor(237, 133, 108),
					{
						{0.0f, 1.026f, {
							{{648.13f, 428.11f}, 0.0f}, {{649.73f, 400.32f}, 27.85f}, {{685.21f, 395.76f}, 63.61f}
						}},
						{0.11f, 2.2f, {
							{{648.13f, 428.11f}, 0.0f}, {{657.55f, 342.72f}, 85.91f}, {{665.46f, 287.64f}, 141.56f}
						}},
						{0.22f, 2.2f, {
							{{623.31f, 446.51f}, 0.0f}, {{598.54f, 268.85f}, 179.38f}
						}}
					},
					{
						{{
							{{619.4f, 411.58f}, 0.0f}, {{621.76f, 396.28f}, 0.16f}, {{623.8f, 369.5f}, 0.41f}, {{631.62f, 356.23f}, 0.6f},
							{{659.89f, 342.36f}, 1.0f}, {{657.17f, 374.16f}, 0.7f}, {{641.07f, 398.43f}, 0.33f}, {{638.47f, 414.99f}, 0.16f}
						}, {
							6, 7, 0, 1, 2, 3, 3, 4, 5, 5, 6, 0, 0, 1, 3,
							3, 5, 0
						}},
						{{
							{{662.09f, 406.39f}, 0.0f}, {{663.87f, 392.55f}, 0.6f}, {{682.31f, 385.28f}, 1.0f}, {{686.48f, 396.31f}, 0.55f},
							{{679.55f, 408.47f}, 0.0f}
						}, {
							3, 4, 0, 0, 1, 2, 2, 3, 0
						}},
						{{
							{{590.38f, 313.05f}, 0.08f}, {{598.33f, 305.67f}, 0.11f}, {{596.92f, 264.27f}, 0.26f}, {{598.94f, 230.72f}, 0.38f},
							{{614.43f, 218.48f}, 0.42f}, {{654.75f, 194.16f}, 0.49f}, {{690.72f, 160.03f}, 0.6f}, {{713.44f, 111.65f}, 0.76f},
							{{728.14f, 71.58f}, 0.9f}, {{755.7f, 41.44f}, 1.0f}, {{769.27f, 59.84f}, 0.93f}, {{742.4f, 86.22f}, 0.84f},
							{{724.33f, 125.1f}, 0.71f}, {{699.69f, 165.14f}, 0.57f}, {{688.83f, 197.49f}, 0.46f}, {{685.94f, 255.94f}, 0.24f},
							{{675.69f, 280.33f}, 0.16f}, {{676.38f, 310.54f}, 0.05f}, {{655.62f, 310.61f}, 0.06f}, {{630.86f, 329.45f}, 0.0f},
							{{625.49f, 330.47f}, 0.0f}, {{612.83f, 331.18f}, 0.0f}, {{604.22f, 324.05f}, 0.03f}
						}, {
							22, 0, 1, 1, 2, 3, 3, 4, 5, 7, 8, 9, 9, 10, 11,
							11, 12, 13, 14, 15, 16, 16, 17, 18, 18, 19, 20, 20, 21, 22,
							22, 1, 3, 6, 7, 9, 9, 11, 13, 14, 16, 18, 18, 20, 22,
							22, 3, 5, 6, 9, 13, 14, 18, 22, 22, 5, 6, 6, 13, 14,
							14, 22, 6
						}}
					},
					{{665.46f, 287.64f}}
				},
				{
					8.29f, 0.2f, 1.26f, FText::AsCultureInvariant(TEXT("1940.05.10")), LOCTEXT("HistoryWesternEurope", "德国进攻西欧"), LOCTEXT("HistoryWesternEuropeDetail", "德军进攻低地国家和法国。"), FColor(237, 133, 108),
					{
						{0.01f, 0.35f, {
							{{577.36f, 511.73f}, 0.0f}, {{568.76f, 514.49f}, 9.03f}, {{555.93f, 506.39f}, 24.2f},
							{{550.12f, 506.33f}, 30.01f}
						}},
						{0.03f, 0.53f, {
							{{579.38f, 537.46f}, 0.0f}, {{568.87f, 534.41f}, 10.94f}, {{555.55f, 536.51f}, 24.42f},
							{{546.36f, 538.3f}, 33.79f}, {{533.31f, 531.24f}, 48.63f}, {{518.09f, 525.96f}, 64.73f},
							{{506.96f, 518.62f}, 78.07f}
						}},
						{0.84f, 0.46f, {
							{{512.92f, 523.28f}, 0.0f}, {{515.48f, 537.61f}, 14.56f}, {{510.02f, 551.09f}, 29.1f}
						}}
					},
					{
						{{
							{{522.79f, 496.14f}, 1.0f}, {{535.58f, 490.79f}, 0.84f}, {{542.38f, 487.24f}, 0.75f},
							{{553.32f, 478.88f}, 0.61f}, {{561.59f, 454.2f}, 0.44f}, {{570.48f, 446.74f}, 0.32f},
							{{584.42f, 445.22f}, 0.16f}, {{600.22f, 452.4f}, 0.0f}, {{599.69f, 459.98f}, 0.03f},
							{{593.68f, 468.24f}, 0.12f}, {{596.76f, 476.98f}, 0.11f}, {{584.76f, 484.55f}, 0.27f},
							{{580.36f, 498.82f}, 0.36f}, {{575.92f, 511.55f}, 0.45f}, {{578.68f, 527.95f}, 0.47f},
							{{578.54f, 544.75f}, 0.52f}, {{568.27f, 543.27f}, 0.63f}, {{554.11f, 530.18f}, 0.75f},
							{{545.87f, 529.02f}, 0.84f}, {{530.34f, 505.36f}, 0.94f}
						}, {
							19, 0, 1, 3, 4, 5, 5, 6, 7, 7, 8, 9, 9,
							10, 11, 11, 12, 13, 13, 14, 15, 15, 16, 17, 17, 18,
							19, 19, 1, 2, 3, 5, 7, 7, 9, 11, 13, 15, 17,
							17, 19, 2, 2, 3, 7, 11, 13, 17, 17, 2, 7, 7,
							11, 17
						}, 60.367f},
						{{
							{{522.79f, 496.14f}, 0.29f}, {{530.34f, 505.36f}, 0.27f}, {{545.87f, 529.02f}, 0.23f},
							{{554.11f, 530.18f}, 0.2f}, {{568.27f, 543.27f}, 0.15f}, {{578.54f, 544.75f}, 0.1f},
							{{596.07f, 558.1f}, 0.04f}, {{606.36f, 560.61f}, 0.0f}, {{596.34f, 577.7f}, 0.07f},
							{{593.37f, 594.19f}, 0.1f}, {{578.34f, 594.91f}, 0.17f}, {{574.93f, 605.48f}, 0.19f},
							{{562.17f, 625.4f}, 0.27f}, {{552.54f, 620.39f}, 0.31f}, {{542.69f, 612.21f}, 0.35f},
							{{526.98f, 619.97f}, 0.42f}, {{513.8f, 607.71f}, 0.47f}, {{500.32f, 607.04f}, 0.53f},
							{{489.39f, 600.77f}, 0.57f}, {{478.08f, 616.51f}, 0.64f}, {{460.19f, 622.92f}, 0.73f},
							{{454.1f, 633.87f}, 0.77f}, {{444.46f, 646.68f}, 0.82f}, {{440.1f, 666.0f}, 0.87f},
							{{427.24f, 679.66f}, 0.94f}, {{412.47f, 674.39f}, 1.0f}, {{426.44f, 642.88f}, 0.9f},
							{{435.38f, 620.39f}, 0.83f}, {{437.92f, 607.43f}, 0.81f}, {{428.8f, 588.48f}, 0.82f},
							{{426.37f, 576.45f}, 0.82f}, {{407.57f, 556.98f}, 0.88f}, {{391.54f, 540.96f}, 0.93f},
							{{399.2f, 532.99f}, 0.89f}, {{420.76f, 533.0f}, 0.79f}, {{445.38f, 543.77f}, 0.7f},
							{{445.42f, 517.18f}, 0.66f}, {{456.41f, 519.14f}, 0.62f}, {{463.43f, 528.73f}, 0.6f},
							{{477.71f, 528.05f}, 0.53f}, {{487.93f, 517.65f}, 0.48f}, {{503.09f, 515.35f}, 0.41f},
							{{506.96f, 497.74f}, 0.37f}
						}, {
							41, 42, 0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 6,
							7, 8, 8, 9, 10, 10, 11, 12, 12, 13, 14, 14, 15,
							16, 16, 17, 18, 18, 19, 20, 20, 21, 22, 22, 23, 24,
							24, 25, 26, 28, 29, 30, 31, 32, 33, 33, 34, 35, 35,
							36, 37, 39, 40, 41, 41, 0, 2, 4, 6, 8, 10, 12,
							14, 14, 16, 18, 22, 24, 26, 30, 31, 33, 35, 37, 38,
							39, 41, 2, 2, 4, 8, 8, 10, 14, 20, 22, 26, 30,
							33, 35, 35, 38, 39, 39, 2, 8, 8, 14, 18, 18, 20,
							26, 28, 30, 35, 35, 39, 8, 18, 26, 27, 28, 35, 8,
							18, 27, 28, 28, 8, 18
						}, 59.774f}
					},
					{{550.12f, 506.33f}, {555.55f, 536.51f}, {510.02f, 551.09f}}
				},
				{
					13.88f, 0.0f, 0.47f, FText::AsCultureInvariant(TEXT("1940.10.28")), LOCTEXT("HistoryGreece", "意大利进攻希腊"), LOCTEXT("HistoryGreeceDetail", "意军自阿尔巴尼亚越境进攻。"), FColor(241, 195, 137),
					{
						{0.0f, 0.36f, {
							{{817.95f, 787.67f}, 0.0f}, {{823.21f, 790.61f}, 6.03f}, {{828.34f, 791.27f}, 11.21f}
						}},
						{0.09f, 0.42f, {
							{{829.83f, 781.54f}, 0.0f}, {{833.27f, 786.1f}, 5.71f}, {{837.43f, 789.59f}, 11.14f}
						}}
					},
					{},
					{{817.95f, 787.67f}, {837.43f, 789.59f}}
				},
				{
					19.167f, 0.1f, 2.105f, FText::AsCultureInvariant(TEXT("1941.04.06")), LOCTEXT("HistoryBalkans1941", "轴心国进攻巴尔干"), LOCTEXT("HistoryBalkans1941Detail", "南斯拉夫和希腊相继失守。"), FColor(237, 133, 108),
					{
						{0.0f, 1.57f, {
							{{731.16f, 627.14f}, 0.0f}, {{764.76f, 651.71f}, 41.62f}, {{818.2f, 667.39f}, 97.32f}
						}},
						{0.11f, 1.995f, {
							{{875.07f, 716.09f}, 0.0f}, {{881.36f, 747.45f}, 31.98f}, {{873.08f, 768.66f}, 54.75f},
							{{895.26f, 833.89f}, 123.66f}
						}}
					},
					{
						{{
							{{696.55f, 652.5f}, 0.0f}, {{717.04f, 626.68f}, 0.04f}, {{751.52f, 632.37f}, 0.22f}, {{788.67f, 642.62f}, 0.42f},
							{{803.08f, 638.0f}, 0.48f}, {{835.62f, 653.1f}, 0.67f}, {{861.85f, 667.9f}, 0.82f}, {{855.38f, 701.83f}, 0.87f},
							{{867.68f, 734.65f}, 1.0f}, {{845.57f, 759.03f}, 0.95f}, {{818.96f, 727.87f}, 0.75f}, {{802.0f, 737.28f}, 0.69f},
							{{783.29f, 727.84f}, 0.58f}, {{768.61f, 714.26f}, 0.48f}, {{745.93f, 701.71f}, 0.34f}, {{723.64f, 687.8f}, 0.21f}
						}, {
							14, 15, 0, 0, 1, 2, 3, 4, 5, 5, 6, 7, 7, 8, 9,
							10, 11, 12, 13, 14, 0, 0, 2, 3, 3, 5, 7, 7, 9, 10,
							10, 12, 13, 13, 0, 3, 3, 7, 10, 10, 13, 3
						}, 61.613f},
						{{
							{{818.6f, 798.51f}, 0.31f}, {{829.09f, 773.5f}, 0.12f}, {{850.66f, 764.68f}, 0.08f}, {{871.56f, 751.03f}, 0.0f},
							{{896.54f, 749.28f}, 0.02f}, {{930.21f, 744.36f}, 0.03f}, {{934.14f, 757.6f}, 0.14f}, {{906.23f, 759.56f}, 0.12f},
							{{890.06f, 776.75f}, 0.23f}, {{868.06f, 768.9f}, 0.14f}, {{875.3f, 804.24f}, 0.44f}, {{894.98f, 825.28f}, 0.64f},
							{{902.36f, 839.71f}, 0.76f}, {{884.93f, 854.81f}, 0.86f}, {{873.51f, 873.69f}, 1.0f}, {{855.27f, 848.7f}, 0.77f},
							{{874.54f, 834.78f}, 0.69f}, {{848.02f, 828.02f}, 0.59f}, {{835.39f, 813.55f}, 0.46f}
						}, {
							18, 0, 1, 2, 3, 4, 4, 5, 6, 7, 8, 9, 10, 11, 12,
							13, 14, 15, 16, 17, 18, 18, 1, 2, 4, 6, 7, 10, 12, 13,
							13, 15, 16, 16, 18, 2, 2, 4, 7, 9, 10, 13, 13, 16, 2,
							2, 7, 9, 9, 13, 2
						}, 61.613f}
					},
					{{818.2f, 667.39f}}
				},
				{
					21.7f, 0.29f, 5.4f, FText::AsCultureInvariant(TEXT("1941.06.22")), LOCTEXT("HistorySovietUnion", "德国入侵苏联"), LOCTEXT("HistorySovietUnionDetail", "德军沿北、中、南三路进攻。"), FColor(237, 133, 108),
					{
						{0.0f, 3.4f, {
							{{823.34f, 406.73f}, 0.0f}, {{849.3f, 408.2f}, 26.0f}, {{883.72f, 378.25f}, 71.64f},
							{{899.53f, 325.5f}, 126.7f}, {{913.65f, 278.05f}, 176.21f}
						}},
						{0.12f, 5.32f, {
							{{854.74f, 479.0f}, 0.0f}, {{906.85f, 425.33f}, 74.8f}, {{967.3f, 390.05f}, 144.79f},
							{{1013.55f, 353.94f}, 203.47f}
						}},
						{0.05f, 3.05f, {
							{{855.25f, 507.75f}, 0.0f}, {{889.17f, 509.25f}, 33.95f}, {{924.39f, 520.14f}, 70.82f},
							{{968.71f, 502.6f}, 118.48f}
						}}
					},
					{
						{{
							{{830.48f, 406.52f}, 0.08f}, {{808.46f, 390.04f}, 0.01f}, {{805.22f, 367.69f}, 0.0f},
							{{809.31f, 341.14f}, 0.01f}, {{831.54f, 354.66f}, 0.08f}, {{847.97f, 348.33f}, 0.13f},
							{{846.74f, 332.12f}, 0.12f}, {{833.1f, 314.42f}, 0.08f}, {{835.08f, 294.76f}, 0.08f},
							{{856.01f, 288.55f}, 0.15f}, {{885.07f, 287.35f}, 0.24f}, {{904.54f, 275.55f}, 0.29f},
							{{914.55f, 274.99f}, 0.33f}, {{919.97f, 291.25f}, 0.34f}, {{941.82f, 294.32f}, 0.41f},
							{{958.17f, 302.32f}, 0.46f}, {{970.87f, 310.59f}, 0.5f}, {{973.92f, 323.76f}, 0.51f},
							{{991.04f, 331.5f}, 0.57f}, {{1006.46f, 342.2f}, 0.62f}, {{1020.17f, 359.43f}, 0.66f},
							{{1025.91f, 374.23f}, 0.68f}, {{1038.09f, 389.21f}, 0.72f}, {{1032.27f, 399.78f}, 0.7f},
							{{1056.75f, 413.36f}, 0.78f}, {{1067.03f, 428.86f}, 0.81f}, {{1066.92f, 447.66f}, 0.82f},
							{{1074.34f, 475.31f}, 0.84f}, {{1091.01f, 482.89f}, 0.9f}, {{1101.78f, 494.97f}, 0.93f},
							{{1117.6f, 509.11f}, 0.98f}, {{1122.59f, 541.95f}, 1.0f}, {{1120.91f, 550.3f}, 1.0f},
							{{1103.36f, 556.14f}, 0.94f}, {{1093.97f, 569.66f}, 0.92f}, {{1096.83f, 583.98f}, 0.93f},
							{{1071.29f, 592.04f}, 0.85f}, {{1062.07f, 588.74f}, 0.82f}, {{1041.43f, 600.37f}, 0.76f},
							{{1020.06f, 597.66f}, 0.69f}, {{1000.37f, 597.66f}, 0.63f}, {{992.79f, 602.4f}, 0.61f},
							{{984.88f, 621.13f}, 0.59f}, {{977.46f, 629.58f}, 0.56f}, {{955.24f, 633.69f}, 0.5f},
							{{947.07f, 618.38f}, 0.47f}, {{945.95f, 602.37f}, 0.46f}, {{934.71f, 586.54f}, 0.43f},
							{{927.32f, 574.15f}, 0.4f}, {{914.36f, 568.01f}, 0.36f}, {{916.05f, 575.7f}, 0.37f},
							{{893.49f, 581.04f}, 0.3f}, {{874.1f, 579.2f}, 0.24f}, {{857.35f, 575.53f}, 0.19f},
							{{847.4f, 554.44f}, 0.15f}, {{848.05f, 536.81f}, 0.15f}, {{848.57f, 523.27f}, 0.15f},
							{{862.89f, 513.74f}, 0.2f}, {{856.02f, 503.33f}, 0.17f}, {{854.49f, 479.54f}, 0.17f},
							{{842.89f, 452.82f}, 0.13f}, {{833.01f, 445.98f}, 0.1f}, {{808.74f, 454.8f}, 0.02f},
							{{834.64f, 423.14f}, 0.1f}
						}, {
							0, 1, 2, 2, 3, 4, 6, 7, 8, 8, 9, 10, 10,
							11, 12, 13, 14, 15, 15, 16, 17, 17, 18, 19, 19, 20,
							21, 21, 22, 23, 23, 24, 25, 27, 28, 29, 29, 30, 31,
							31, 32, 33, 34, 35, 36, 37, 38, 39, 41, 42, 43, 43,
							44, 45, 46, 47, 48, 49, 50, 51, 51, 52, 53, 53, 54,
							55, 55, 56, 57, 57, 58, 59, 61, 62, 63, 0, 2, 4,
							6, 8, 10, 10, 12, 13, 13, 15, 17, 17, 19, 21, 23,
							25, 26, 27, 29, 31, 33, 34, 36, 37, 39, 40, 41, 43,
							45, 49, 51, 53, 53, 55, 57, 60, 61, 63, 63, 0, 4,
							5, 6, 10, 10, 13, 17, 17, 21, 23, 23, 26, 27, 27,
							31, 33, 33, 36, 37, 40, 41, 45, 49, 53, 57, 59, 60,
							63, 63, 4, 5, 5, 10, 17, 17, 23, 27, 27, 33, 37,
							40, 45, 46, 48, 49, 57, 59, 63, 5, 5, 17, 27, 27,
							37, 40, 40, 46, 48, 48, 57, 59, 59, 5, 27, 27, 40,
							48, 48, 59, 27
						}, 57.7f},
						{{
							{{1044.48f, 601.71f}, 0.19f}, {{1064.81f, 608.56f}, 0.49f}, {{1080.0f, 610.26f}, 0.71f},
							{{1096.16f, 603.04f}, 0.94f}, {{1100.28f, 608.48f}, 1.0f}, {{1084.12f, 615.99f}, 0.77f},
							{{1070.77f, 627.52f}, 0.58f}, {{1058.65f, 636.44f}, 0.41f}, {{1054.89f, 634.77f}, 0.36f},
							{{1052.92f, 627.39f}, 0.32f}, {{1043.83f, 624.14f}, 0.19f}, {{1030.86f, 621.24f}, 0.0f},
							{{1036.47f, 614.68f}, 0.08f}, {{1045.87f, 608.18f}, 0.21f}
						}, {
							13, 0, 1, 2, 3, 4, 5, 6, 7, 7, 8, 9, 10,
							11, 12, 12, 13, 1, 2, 4, 5, 5, 7, 9, 9, 10,
							12, 12, 1, 2, 2, 5, 9, 9, 12, 2
						}, 56.355f}
					},
					{{913.65f, 278.05f}, {1013.55f, 353.94f}, {968.71f, 502.6f}}
				},
				{
					27.161f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1941.12.06")), LOCTEXT("HistoryMoscowCounterattack", "苏军在莫斯科反攻"), LOCTEXT("HistoryMoscowCounterattackDetail", "德军从莫斯科近郊后撤。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1037.99f, 344.48f}, 0.0f}, {{1027.51f, 349.7f}, 11.71f}, {{1014.33f, 358.51f}, 27.56f}
						}},
						{0.11f, 0.64f, {
							{{1006.39f, 324.64f}, 0.0f}, {{998.87f, 329.52f}, 8.97f}, {{995.28f, 336.13f}, 16.49f}
						}}
					},
					{},
					{{1037.99f, 344.48f}}
				},
				{
					33.9f, 0.1f, 3.51f, FText::AsCultureInvariant(TEXT("1942.06.28")), LOCTEXT("HistoryCaseBlue", "德军进攻顿河与高加索"), LOCTEXT("HistoryCaseBlueDetail", "德军逼近伏尔加河，向高加索推进。"), FColor(237, 133, 108),
					{
						{0.0f, 3.4f, {
							{{1059.82f, 465.07f}, 0.0f}, {{1093.8f, 436.14f}, 44.63f}, {{1124.79f, 478.2f}, 96.87f},
							{{1185.61f, 483.36f}, 157.9f}, {{1200.95f, 476.18f}, 174.85f}
						}},
						{0.11f, 3.4f, {
							{{1137.73f, 540.64f}, 0.0f}, {{1144.26f, 597.78f}, 57.52f}, {{1165.75f, 602.15f}, 79.45f},
							{{1230.25f, 593.57f}, 144.52f}
						}}
					},
					{
						{{
							{{1062.07f, 501.4f}, 0.0f}, {{1068.44f, 462.7f}, 0.02f}, {{1092.71f, 434.89f}, 0.14f}, {{1111.91f, 472.4f}, 0.27f},
							{{1146.71f, 476.49f}, 0.47f}, {{1173.66f, 470.73f}, 0.62f}, {{1200.72f, 475.17f}, 0.77f}, {{1205.91f, 489.17f}, 0.81f},
							{{1189.69f, 512.99f}, 0.72f}, {{1185.39f, 518.55f}, 0.7f}, {{1190.15f, 549.71f}, 0.74f}, {{1226.33f, 548.89f}, 0.95f},
							{{1232.0f, 555.47f}, 0.98f}, {{1232.0f, 597.09f}, 1.0f}, {{1230.92f, 596.9f}, 0.99f}, {{1205.9f, 617.46f}, 0.86f},
							{{1167.82f, 612.53f}, 0.65f}, {{1140.77f, 622.54f}, 0.5f}, {{1123.24f, 612.78f}, 0.39f}, {{1115.98f, 598.99f}, 0.35f},
							{{1122.44f, 577.45f}, 0.37f}, {{1134.23f, 538.86f}, 0.42f}, {{1108.32f, 541.2f}, 0.28f}
						}, {
							21, 22, 0, 0, 1, 2, 4, 5, 6, 6, 7, 8, 10, 11, 12,
							12, 13, 14, 14, 15, 16, 16, 17, 18, 18, 19, 20, 21, 0, 2,
							4, 6, 8, 10, 12, 14, 14, 16, 18, 18, 20, 21, 21, 2, 3,
							3, 4, 8, 10, 14, 18, 21, 3, 8, 9, 10, 18, 21, 8, 9,
							9, 18, 21
						}, 41.036f}
					},
					{{1200.95f, 476.18f}}
				},
				{
					37.71f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1942.10.23")), LOCTEXT("HistoryElAlamein", "阿拉曼反攻"), LOCTEXT("HistoryElAlameinDetail", "英军突破阿拉曼防线，轴心国向西撤退。"), FColor(113, 195, 227),
					{
						{0.0f, 2.2f, {
							{{1047.39f, 984.67f}, 0.0f}, {{1027.71f, 997.68f}, 23.59f}, {{973.02f, 987.56f}, 79.21f},
							{{915.5f, 983.86f}, 136.85f}
						}}
					},
					{},
					{{1027.71f, 997.68f}}
				},
				{
					38.6f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1942.11.19")), LOCTEXT("HistoryStalingradCounterattack", "斯大林格勒反攻"), LOCTEXT("HistoryStalingradCounterattackDetail", "苏军南北合围，德军第六集团军被包围。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1165.5f, 467.07f}, 0.0f}, {{1176.11f, 473.35f}, 12.32f}, {{1186.13f, 482.87f}, 26.16f}
						}},
						{0.11f, 0.64f, {
							{{1210.41f, 494.8f}, 0.0f}, {{1196.7f, 490.77f}, 14.29f}, {{1186.13f, 482.87f}, 27.48f}
						}}
					},
					{},
					{{1200.95f, 476.18f}}
				},
				{
					44.387f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1943.05.13")), LOCTEXT("HistoryTunisiaSurrender", "北非战事结束"), LOCTEXT("HistoryTunisiaSurrenderDetail", "轴心国在突尼斯的部队投降。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{596.36f, 894.69f}, 0.0f}, {{616.86f, 878.39f}, 26.19f}, {{621.43f, 870.33f}, 35.46f}
						}}
					},
					{},
					{{621.43f, 870.33f}}
				},
				{
					46.129f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1943.07.05")), LOCTEXT("HistoryKursk", "库尔斯克会战"), LOCTEXT("HistoryKurskDetail", "苏军阻住德军攻势，随后转入反攻。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{1048.2f, 448.83f}, 0.0f}, {{1050.66f, 435.84f}, 13.23f}, {{1037.62f, 419.23f}, 34.35f}
						}},
						{0.11f, 0.64f, {
							{{1062.67f, 474.61f}, 0.0f}, {{1063.7f, 486.02f}, 11.46f}, {{1061.34f, 491.25f}, 17.2f}
						}}
					},
					{},
					{{1048.2f, 448.83f}}
				},
				{
					48.067f, 0.1f, 0.65f, FText::AsCultureInvariant(TEXT("1943.09.03")), LOCTEXT("HistoryItalianMainland", "盟军登陆意大利本土"), LOCTEXT("HistoryItalianMainlandDetail", "意大利宣布停战，德军占领其中北部。"), FColor(113, 195, 227),
					{
						{0.0f, 0.55f, {
							{{731.03f, 838.2f}, 0.0f}, {{733.05f, 840.21f}, 2.85f}, {{737.61f, 815.69f}, 27.78f},
							{{744.64f, 809.79f}, 36.96f}
						}}
					},
					{
						{{
							{{575.11f, 658.68f}, 0.18f}, {{580.44f, 636.36f}, 0.41f}, {{606.1f, 624.06f}, 0.63f}, {{641.4f, 618.78f}, 0.83f},
							{{671.07f, 614.91f}, 1.0f}, {{698.54f, 627.77f}, 1.0f}, {{695.86f, 651.22f}, 0.78f}, {{671.38f, 655.37f}, 0.63f},
							{{673.04f, 686.26f}, 0.36f}, {{684.91f, 700.0f}, 0.28f}, {{658.46f, 708.2f}, 0.1f}, {{633.72f, 700.59f}, 0.06f},
							{{622.86f, 686.47f}, 0.14f}, {{593.82f, 687.7f}, 0.0f}
						}, {
							12, 13, 0, 0, 1, 2, 2, 3, 4, 4, 5, 6, 8, 9, 10,
							10, 11, 12, 12, 0, 2, 2, 4, 6, 7, 8, 10, 10, 12, 2,
							2, 6, 7, 7, 10, 2
						}, 67.8f},
						{{
							{{633.72f, 700.59f}, 0.57f}, {{658.46f, 708.2f}, 0.64f}, {{684.91f, 700.0f}, 1.0f}, {{705.02f, 728.38f}, 0.68f},
							{{716.23f, 740.07f}, 0.57f}, {{701.55f, 752.33f}, 0.25f}, {{697.26f, 759.84f}, 0.08f}, {{677.31f, 755.11f}, 0.0f},
							{{656.02f, 739.69f}, 0.09f}, {{641.77f, 715.73f}, 0.38f}
						}, {
							8, 9, 0, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7, 8, 0,
							0, 1, 3, 3, 5, 7, 7, 0, 3
						}, 57.1f}
					},
					{{733.05f, 840.21f}}
				},
				{
					52.419f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1944.01.14")), LOCTEXT("HistoryLeningradRelief", "列宁格勒解围"), LOCTEXT("HistoryLeningradReliefDetail", "苏军反攻，解除对列宁格勒的封锁。"), FColor(113, 195, 227),
					{
						{0.0f, 0.683f, {
							{{913.91f, 267.58f}, 0.0f}, {{904.15f, 279.27f}, 15.23f}, {{896.94f, 285.89f}, 25.02f},
							{{893.37f, 302.87f}, 42.37f}
						}},
						{0.11f, 0.64f, {
							{{934.34f, 300.01f}, 0.0f}, {{920.64f, 294.23f}, 14.87f}, {{906.86f, 283.9f}, 32.1f}
						}}
					},
					{},
					{{913.91f, 267.58f}}
				},
				{
					57.167f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1944.06.06")), LOCTEXT("HistoryNormandyLanding", "诺曼底登陆"), LOCTEXT("HistoryNormandyLandingDetail", "盟军越过英吉利海峡，在法国开辟战线。"), FColor(113, 195, 227),
					{
						{0.0f, 0.64f, {
							{{455.17f, 491.24f}, 0.0f}, {{456.31f, 517.3f}, 26.08f}, {{454.83f, 526.34f}, 35.24f}
						}},
						{0.11f, 0.715f, {
							{{465.77f, 492.31f}, 0.0f}, {{467.55f, 504.66f}, 12.47f}, {{463.06f, 529.69f}, 37.9f},
							{{467.09f, 534.69f}, 44.32f}
						}}
					},
					{},
					{{463.06f, 529.69f}}
				},
				{
					57.7f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1944.06.22")), LOCTEXT("HistoryBagration", "巴格拉季昂行动"), LOCTEXT("HistoryBagrationDetail", "苏军击溃德军中央集团军群，解放白俄罗斯。"), FColor(113, 195, 227),
					{
						{0.0f, 1.009f, {
							{{938.69f, 385.82f}, 0.0f}, {{945.26f, 401.58f}, 17.07f}, {{919.26f, 414.58f}, 46.14f},
							{{906.85f, 425.33f}, 62.55f}
						}},
						{0.11f, 0.721f, {
							{{937.78f, 452.14f}, 0.0f}, {{935.11f, 439.46f}, 12.95f}, {{930.25f, 438.34f}, 17.95f},
							{{906.85f, 425.33f}, 44.72f}
						}}
					},
					{},
					{{906.85f, 425.33f}}
				},
				{
					59.774f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1944.08.25")), LOCTEXT("HistoryParisLiberation", "巴黎解放"), LOCTEXT("HistoryParisLiberationDetail", "盟军与法国抵抗力量进入巴黎。"), FColor(113, 195, 227),
					{
						{0.0f, 0.694f, {
							{{467.61f, 546.21f}, 0.0f}, {{487.37f, 550.63f}, 20.24f}, {{506.14f, 551.96f}, 39.07f},
							{{510.02f, 551.09f}, 43.04f}
						}}
					},
					{},
					{{510.02f, 551.09f}}
				},
				{
					63.484f, 0.1f, 0.65f, FText::AsCultureInvariant(TEXT("1944.12.16")), LOCTEXT("HistoryArdennesCounteroffensive", "阿登反击"), LOCTEXT("HistoryArdennesCounteroffensiveDetail", "德军一度突入阿登，最终被盟军击退。"), FColor(237, 133, 108),
					{
						{0.0f, 0.55f, {
							{{581.84f, 520.41f}, 0.0f}, {{576.05f, 526.62f}, 8.48f}, {{569.18f, 530.62f}, 16.44f},
							{{561.97f, 526.64f}, 24.67f}
						}}
					},
					{
						{{
							{{581.57f, 519.87f}, 0.0f}, {{584.19f, 528.33f}, 0.0f}, {{575.58f, 534.72f}, 0.47f}, {{568.05f, 531.76f}, 0.77f},
							{{561.3f, 526.8f}, 1.0f}, {{571.75f, 521.76f}, 0.46f}
						}, {
							4, 5, 0, 0, 1, 2, 2, 3, 4, 4, 0, 2
						}, 64.484f}
					},
					{{569.18f, 530.62f}}
				},
				{
					64.355f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.01.12")), LOCTEXT("HistoryVistulaOder", "维斯瓦河至奥得河攻势"), LOCTEXT("HistoryVistulaOderDetail", "苏军解放华沙，推进至奥得河。"), FColor(113, 195, 227),
					{
						{0.0f, 1.992f, {
							{{818.88f, 492.82f}, 0.0f}, {{789.94f, 493.14f}, 28.95f}, {{752.31f, 511.75f}, 70.92f},
							{{714.91f, 474.75f}, 123.53f}
						}},
						{0.11f, 1.616f, {
							{{813.25f, 479.83f}, 0.0f}, {{787.95f, 480.85f}, 25.32f}, {{750.01f, 478.67f}, 63.32f},
							{{713.18f, 480.56f}, 100.19f}
						}}
					},
					{},
					{{813.25f, 479.83f}}
				},
				{
					66.194f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.03.07")), LOCTEXT("HistoryRhineCrossing", "盟军渡过莱茵河"), LOCTEXT("HistoryRhineCrossingDetail", "盟军夺取雷马根铁路桥，进入德国腹地。"), FColor(113, 195, 227),
					{
						{0.0f, 0.844f, {
							{{578.79f, 511.9f}, 0.0f}, {{591.78f, 509.55f}, 13.2f}, {{595.15f, 518.82f}, 23.06f},
							{{605.88f, 511.51f}, 36.05f}, {{616.89f, 499.56f}, 52.3f}
						}}
					},
					{},
					{{595.15f, 518.82f}}
				},
				{
					67.5f, 0.1f, 0.65f, FText::AsCultureInvariant(TEXT("1945.04.16")), LOCTEXT("HistoryBerlinOffensive", "柏林战役"), LOCTEXT("HistoryBerlinOffensiveDetail", "苏军从奥得河方向进攻，柏林随后陷落。"), FColor(113, 195, 227),
					{
						{0.0f, 0.45f, {
							{{714.45f, 475.76f}, 0.0f}, {{710.44f, 475.74f}, 4.01f}, {{698.86f, 475.83f}, 15.58f},
							{{695.31f, 476.01f}, 19.14f}
						}},
						{0.11f, 0.45f, {
							{{704.87f, 500.46f}, 0.0f}, {{699.7f, 489.51f}, 12.11f}, {{695.66f, 481.08f}, 21.45f},
							{{695.31f, 476.01f}, 26.53f}
						}}
					},
					{
						{{
							{{676.09f, 454.68f}, 0.89f}, {{709.24f, 456.5f}, 0.12f}, {{714.77f, 473.24f}, 0.0f}, {{712.16f, 493.96f}, 0.07f},
							{{685.3f, 501.06f}, 0.69f}, {{671.64f, 487.91f}, 1.0f}
						}, {
							4, 5, 0, 0, 1, 2, 2, 3, 4, 4, 0, 2
						}}
					},
					{{695.31f, 476.01f}}
				},
				{
					68.226f, 0.0f, 0.0f, FText::AsCultureInvariant(TEXT("1945.05.08")), LOCTEXT("HistoryGermanSurrender", "德国无条件投降"), LOCTEXT("HistoryGermanSurrenderDetail", "投降文书生效，欧洲战事结束。"), FColor(113, 195, 227),
					{},
					{},
					{{697.14f, 477.06f}}
				}
			};

			return bEurope ? Europe : EastAsia;
		}

		FVector2D SourceSize;
		FVector4 GameRect;
		FSlateFontInfo Font;
		FSlateFontInfo HeadingFont;
		mutable TMap<const FPhase*, FEventLabels> EventLabels;
		mutable double PlaybackStartedAt = 0.0;
		bool bAnchorToRight = false;
		bool bEurope = false;
		bool bPreparedText = false;
		mutable int32 DisplayedMonths = INDEX_NONE;
		mutable FText DisplayedMonth;
	};

	const FStrategicMapLoadingScreenData& Data = UAsyncLoadingScreenLibrary::GetStrategicMapLoadingScreenData();
	if (IsValid(Data.Background))
	{
		BackgroundPixelSize = FVector2D(Data.Background->GetSizeX(), Data.Background->GetSizeY());
	}
	GameViewportRectPixels = Data.GameViewportRectPixels;
	bAnchorBackgroundToRight = Data.bAnchorBackgroundToRight;

	TSharedRef<SOverlay> Root = SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(StrategicMapLoadingScreen::SStrategicMapBackdrop)
			.Background(Data.Background)
			.BackgroundPixelSize(BackgroundPixelSize)
			.GameViewportRectPixels(GameViewportRectPixels)
			.AnchorBackgroundToRight(bAnchorBackgroundToRight)
		];


	const FName BackgroundName = GetFNameSafe(Data.Background);
	const bool bEuropeHistory = BackgroundName == TEXT("BackgroundEurope");
	if (bEuropeHistory || BackgroundName == TEXT("BackgroupEastAsia"))
	{
		Root->AddSlot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			[
				SNew(SHistoryRouteOverlay, BackgroundPixelSize, GameViewportRectPixels, bAnchorBackgroundToRight,
					bEuropeHistory)
				.Visibility(EVisibility::HitTestInvisible)
			];
	}

	const FSlateFontInfo PanelFont = GetDefault<ULoadingScreenSettings>()->GetReadableFont(false);
	const bool bPreparedProgress = LoadingScreenText::NeedsPreparation();
	const FSlateFontInfo PercentFont = bPreparedProgress ? LoadingScreenText::GetScriptFont(PanelFont) : PanelFont;
	const auto MakeProgressLabel = [&](bool bStage, FLinearColor Color) -> TSharedRef<SWidget>
	{
		if (bPreparedProgress)
		{
			return SNew(LoadingScreenText::SPreparedText)
				.Text_Lambda([bStage] { return LoadingScreenText::GetProgress(bStage); })
				.Color(Color);
		}

		return SNew(STextBlock)
			.Text_Lambda([bStage]
			{
				return bStage ? UAsyncLoadingScreenLibrary::GetLoadingStageText() :
					UAsyncLoadingScreenLibrary::GetLoadingDetailText();
			})
			.Font(PanelFont)
			.ColorAndOpacity(Color)
			.AutoWrapText(true);
	};
	const auto MakeProgressPanel = [&]()
	{
		const FLinearColor Brass(0.77f, 0.63f, 0.38f);
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				[
					MakeProgressLabel(true, Brass)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(12.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text_Lambda([]
					{
						const float Progress = UAsyncLoadingScreenLibrary::GetEstimatedLoadingProgress();
						return Progress > 0.0f ? FText::AsPercent(Progress) : FText::GetEmpty();
					})
					.Font(PercentFont)
					.TextShapingMethod(bPreparedProgress
						? TOptional<ETextShapingMethod>(ETextShapingMethod::KerningOnly) : TOptional<ETextShapingMethod>())
					.ColorAndOpacity(Brass)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				MakeProgressLabel(false, FLinearColor(0.65f, 0.69f, 0.64f))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 9.0f, 0.0f, 0.0f)
			[
				SNew(SProgressBar)
				.Percent_Lambda([]
				{
					return TOptional<float>(UAsyncLoadingScreenLibrary::GetEstimatedLoadingProgress());
				})
				.FillColorAndOpacity(Brass)
			];
	};

	Root->AddSlot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Fill)
		.Padding(PanelMargin, 20.0f, PanelMargin, 20.0f)
		[
			SNew(SBox)
			.WidthOverride(this, &SStrategicMapLayout::GetLeftPanelWidth)
			.Visibility(this, &SStrategicMapLayout::GetLeftPrimaryVisibility)
			[
				MakeProgressPanel()
			]
		];


	Root->AddSlot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Fill)
		.Padding(PanelMargin, 20.0f, PanelMargin, 20.0f)
		[
			SNew(SBox)
			.WidthOverride(this, &SStrategicMapLayout::GetRightPanelWidth)
			.Visibility(this, &SStrategicMapLayout::GetRightPrimaryVisibility)
			[
				MakeProgressPanel()
			]
		];


	AddLoadingCompleteTextSlot(Root, Settings);
	ChildSlot[Root];
}

FVector2D SStrategicMapLayout::GetViewportSize() const
{
	const FVector2D Size = GetTickSpaceGeometry().GetLocalSize();
	return Size.IsNearlyZero() ? FVector2D(1920.0f, 1080.0f) : Size;
}

void SStrategicMapLayout::GetOutsideWidths(float& OutLeftWidth, float& OutRightWidth) const
{
	const FVector2D ViewSize = GetViewportSize();
	const StrategicMapLoadingScreen::FPlacedBackground Placement = StrategicMapLoadingScreen::PlaceBackground(
		ViewSize,
		BackgroundPixelSize,
		GameViewportRectPixels,
		bAnchorBackgroundToRight);
	 const float FrameWidth = 120.0f * (Placement.GameRect.Right - Placement.GameRect.Left) / GameViewportRectPixels.Z; OutLeftWidth = FMath::Clamp(Placement.GameRect.Left - FrameWidth , 0.0f, ViewSize.X);
	OutRightWidth = FMath::Clamp(ViewSize.X - Placement.GameRect.Right - FrameWidth , 0.0f, ViewSize.X);
}

FOptionalSize SStrategicMapLayout::GetLeftPanelWidth() const
{
	float LeftWidth = 0.0f;
	float RightWidth = 0.0f;
	GetOutsideWidths(LeftWidth, RightWidth);
	return FMath::Max(LeftWidth - PanelMargin * 2.0f, 0.0f);
}

FOptionalSize SStrategicMapLayout::GetRightPanelWidth() const
{
	float LeftWidth = 0.0f;
	float RightWidth = 0.0f;
	GetOutsideWidths(LeftWidth, RightWidth);
	return FMath::Max(RightWidth - PanelMargin * 2.0f, 0.0f);
}

bool SStrategicMapLayout::IsPrimaryPanelOnLeft() const
{
	float LeftWidth = 0.0f;
	float RightWidth = 0.0f;
	GetOutsideWidths(LeftWidth, RightWidth);
	return LeftWidth >= RightWidth;
}

EVisibility SStrategicMapLayout::GetLeftPrimaryVisibility() const
{
	return IsPrimaryPanelOnLeft() ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SStrategicMapLayout::GetLeftSecondaryVisibility() const
{
	return IsPrimaryPanelOnLeft() ? EVisibility::Collapsed : EVisibility::Visible;
}

EVisibility SStrategicMapLayout::GetRightPrimaryVisibility() const
{
	return IsPrimaryPanelOnLeft() ? EVisibility::Collapsed : EVisibility::Visible;
}

EVisibility SStrategicMapLayout::GetRightSecondaryVisibility() const
{
	return IsPrimaryPanelOnLeft() ? EVisibility::Visible : EVisibility::Collapsed;
}

#undef LOCTEXT_NAMESPACE

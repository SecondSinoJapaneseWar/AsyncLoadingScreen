/************************************************************************************
 *																					*
 * Copyright (C) 2020 Truong Bui.													*
 * Website:	https://github.com/truong-bui/AsyncLoadingScreen						*
 * Licensed under the MIT License. See 'LICENSE' file for full license information. *
 *																					*
 ************************************************************************************/


#include "AsyncLoadingScreenLibrary.h"
#include "AsyncLoadingScreen.h"
#include "MoviePlayer.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeLock.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

int32 UAsyncLoadingScreenLibrary::DisplayBackgroundIndex = -1;
int32 UAsyncLoadingScreenLibrary::DisplayTipTextIndex = -1;
int32 UAsyncLoadingScreenLibrary::DisplayMovieIndex = -1;
bool  UAsyncLoadingScreenLibrary::bShowLoadingScreen = true;
bool UAsyncLoadingScreenLibrary::bUseStrategicMapLoadingScreen = false;
bool UAsyncLoadingScreenLibrary::bWaitForGameplayReady = false;
bool UAsyncLoadingScreenLibrary::bLoadingProgressTrackingActive = false;
TStrongObjectPtr<UTexture2D> UAsyncLoadingScreenLibrary::StrategicMapBackground;
FStrategicMapLoadingScreenData UAsyncLoadingScreenLibrary::StrategicMapLoadingScreenData;
FCriticalSection UAsyncLoadingScreenLibrary::LoadingProgressMutex;
FText UAsyncLoadingScreenLibrary::LoadingStageText;
FText UAsyncLoadingScreenLibrary::LoadingDetailText;
FString UAsyncLoadingScreenLibrary::LoadingHistoryKey;
double UAsyncLoadingScreenLibrary::LoadingStartedAtSeconds = 0.0;
float UAsyncLoadingScreenLibrary::LoadingExpectedDurationSeconds = 12.0f;
float UAsyncLoadingScreenLibrary::LoadingReportedProgress = 0.0f;

namespace
{
	const TCHAR* LoadingHistorySection = TEXT("AsyncLoadingScreen.LoadingHistory");
}

void UAsyncLoadingScreenLibrary::SetDisplayBackgroundIndex(int32 BackgroundIndex)
{
	UAsyncLoadingScreenLibrary::DisplayBackgroundIndex = BackgroundIndex;

	// Winyunq's two strategic backgrounds use the same stable index contract as
	// the original manual-background API. Keeping this bridge on the established
	// exported function also lets older project modules opt into the new layout.
	const bool bEurope = BackgroundIndex == 1;
	const TCHAR* BackgroundPath = bEurope
		? TEXT("/Game/UI/LoadingScreen/BackgroundEurope.BackgroundEurope")
		: TEXT("/Game/UI/LoadingScreen/BackgroupEastAsia.BackgroupEastAsia");
	if (BackgroundIndex == 0 || BackgroundIndex == 1)
	{
		if (UTexture2D* Background = LoadObject<UTexture2D>(nullptr, BackgroundPath))
		{
			SetStrategicMapLoadingScreen(
				Background,
				bEurope ? 832.0f : 2702.0f,
				112.0f,
				4096.0f,
				4096.0f,
				!bEurope,
				FText::FromString(bEurope ? TEXT("欧洲战区 · PVE 1939") : TEXT("东亚战区 · PVE-R 1936")),
				FText::FromString(bEurope
					? TEXT("正在建立欧洲战场。游戏场景保持 4096×4096 原始比例；右侧扩展区显示行动简报与载入状态。\n\n目标地图：/Game/Map/Europe/64")
					: TEXT("正在建立东亚战场。游戏场景保持 4096×4096 原始比例；左侧扩展区显示行动简报与载入状态。\n\n目标地图：/Game/Map/EastAsia/64")),
				FText::FromString(bEurope ? TEXT("1939 · EUROPE") : TEXT("1936 · EAST ASIA")),
				FText::FromString(bEurope
					? TEXT("1939.01.01  战役开局\n1939.09.01  战争爆发\n\n法国城市将按威胁异步评估防线。")
					: TEXT("1936.01.01  战役开局\n1937.07.07  敌对生效\n\n中日初始中立，城市与席位沿用地标 Team Index。")));
			return;
		}
	}

	ClearStrategicMapLoadingScreen();
}

void UAsyncLoadingScreenLibrary::SetDisplayTipTextIndex(int32 TipTextIndex)
{
	UAsyncLoadingScreenLibrary::DisplayTipTextIndex = TipTextIndex;
}

void UAsyncLoadingScreenLibrary::SetDisplayMovieIndex(int32 MovieIndex)
{
	UAsyncLoadingScreenLibrary::DisplayMovieIndex = MovieIndex;	
}

void UAsyncLoadingScreenLibrary::SetEnableLoadingScreen(bool bIsEnableLoadingScreen)
{
	bShowLoadingScreen = bIsEnableLoadingScreen;
}

void UAsyncLoadingScreenLibrary::SetStrategicMapLoadingScreen(
	UTexture2D* Background,
	const float GameViewportLeft,
	const float GameViewportTop,
	const float GameViewportWidth,
	const float GameViewportHeight,
	const bool bAnchorBackgroundToRight,
	FText PrimaryTitle,
	FText PrimaryBody,
	FText SecondaryTitle,
	FText SecondaryBody)
{
	bUseStrategicMapLoadingScreen = IsValid(Background)
		&& GameViewportWidth > 0.0f
		&& GameViewportHeight > 0.0f;
	bWaitForGameplayReady = bUseStrategicMapLoadingScreen;

	StrategicMapBackground.Reset(bUseStrategicMapLoadingScreen ? Background : nullptr);
	StrategicMapLoadingScreenData.Background = StrategicMapBackground.Get();
	StrategicMapLoadingScreenData.GameViewportRectPixels = FVector4(
		GameViewportLeft,
		GameViewportTop,
		GameViewportWidth,
		GameViewportHeight);
	StrategicMapLoadingScreenData.bAnchorBackgroundToRight = bAnchorBackgroundToRight;
	StrategicMapLoadingScreenData.PrimaryTitle = MoveTemp(PrimaryTitle);
	StrategicMapLoadingScreenData.PrimaryBody = MoveTemp(PrimaryBody);
	StrategicMapLoadingScreenData.SecondaryTitle = MoveTemp(SecondaryTitle);
	StrategicMapLoadingScreenData.SecondaryBody = MoveTemp(SecondaryBody);
}

void UAsyncLoadingScreenLibrary::ClearStrategicMapLoadingScreen()
{
	bUseStrategicMapLoadingScreen = false;
	bWaitForGameplayReady = false;
	StrategicMapBackground.Reset();
	StrategicMapLoadingScreenData = FStrategicMapLoadingScreenData();
}

void UAsyncLoadingScreenLibrary::SetWaitForGameplayReady(const bool bShouldWait)
{
	bWaitForGameplayReady = bShouldWait;
}

void UAsyncLoadingScreenLibrary::StartLoadingScreen(
	const UObject* WorldContextObject)
{
	UGameViewportClient* TargetViewport = nullptr;
	if (GEngine && WorldContextObject)
	{
		if (const UWorld* World = GEngine->GetWorldFromContextObject(
			WorldContextObject,
			EGetWorldErrorMode::ReturnNull))
		{
			if (const FWorldContext* WorldContext =
				GEngine->GetWorldContextFromWorld(World))
			{
				TargetViewport = WorldContext->GameViewport;
			}
		}
	}

	if (FAsyncLoadingScreenModule::IsAvailable())
	{
		FAsyncLoadingScreenModule::Get().StartLoadingScreen(TargetViewport);
	}
}

void UAsyncLoadingScreenLibrary::BeginLoadingProgressTracking()
{
	

	FScopeLock Lock(&LoadingProgressMutex);
	bLoadingProgressTrackingActive = true;
	
	LoadingStartedAtSeconds = FPlatformTime::Seconds();
	
	LoadingReportedProgress = 0.0f;
	LoadingStageText = NSLOCTEXT("AsyncLoadingScreen", "LoadingMapPackages","正在载入战区地图");
	LoadingDetailText = NSLOCTEXT("AsyncLoadingScreen",
		"LoadingRealWork", "正在读取地图包与依赖资源");
}

void UAsyncLoadingScreenLibrary::UpdateLoadingProgress(
	FText Stage,
	FText Detail,
	 float Progress)
{
	 { FScopeLock Lock(&LoadingProgressMutex);
	if (!bLoadingProgressTrackingActive)
	
		return;
	
	LoadingStageText = MoveTemp(Stage);
	LoadingDetailText = MoveTemp(Detail);
	LoadingReportedProgress = FMath::Max(
		LoadingReportedProgress,
		FMath::Clamp(Progress, 0.0f, 0.99f)); UE_LOG(LogAsyncLoadingScreen, VeryVerbose, TEXT("LoadingProgress: %.3f | %s | %s"),
					LoadingReportedProgress, *LoadingStageText.ToString(), *LoadingDetailText.ToString());
			}
			if (GIsEditor && IsInGameThread() && FSlateApplication::IsInitialized())
			{
				FSlateApplication& Slate = FSlateApplication::Get();
				static double LastDrawTime = 0.0;
				const double Now = FPlatformTime::Seconds();
				if ( Now - LastDrawTime >= 1.0 / 30.0)
				{
					LastDrawTime = Now;
					TRACE_CPUPROFILER_EVENT_SCOPE(LoadingScreenProgressDraw);
					 const bool bWasTicking = Slate.IsTicking(); Slate.Tick(ESlateTickType::TimeAndWidgets );
								if (!bWasTicking) Slate.GetRenderer()->EndFrame( );
					Slate.GetRenderer()->Sync();
				}
			} 
}

float UAsyncLoadingScreenLibrary::GetEstimatedLoadingProgress()
{
	FScopeLock Lock(&LoadingProgressMutex);
	// Return the progress reported by engine loading and gameplay readiness.
	// Elapsed time does not advance the reported progress.
	return bLoadingProgressTrackingActive ? LoadingReportedProgress : 0.0f;
	
}

FText UAsyncLoadingScreenLibrary::GetLoadingStageText()
{
	FScopeLock Lock(&LoadingProgressMutex);
	return LoadingStageText;
}

FText UAsyncLoadingScreenLibrary::GetLoadingDetailText()
{
	FScopeLock Lock(&LoadingProgressMutex);
	return LoadingDetailText;
}

void UAsyncLoadingScreenLibrary::StopLoadingScreen()
{
	FString CompletedHistoryKey;
	float CompletedSeconds = 0.0f;
	{
		FScopeLock Lock(&LoadingProgressMutex);
		if (bLoadingProgressTrackingActive)
		{
			CompletedHistoryKey = LoadingHistoryKey;
			CompletedSeconds = static_cast<float>(
				FPlatformTime::Seconds() - LoadingStartedAtSeconds);
			LoadingReportedProgress = 1.0f;
			LoadingStageText = FText::FromString(TEXT("战区已就绪"));
			LoadingDetailText = FText::FromString(TEXT("正在部署指挥界面"));
			bLoadingProgressTrackingActive = false;
		}
	}

	if (GConfig && !CompletedHistoryKey.IsEmpty() && CompletedSeconds > 0.0f)
	{
		const FString AverageKey = CompletedHistoryKey + TEXT("AverageSeconds");
		const FString SamplesKey = CompletedHistoryKey + TEXT("Samples");
		float PreviousAverage = CompletedSeconds;
		int32 PreviousSamples = 0;
		GConfig->GetFloat(
			LoadingHistorySection, *AverageKey, PreviousAverage, GGameUserSettingsIni);
		GConfig->GetInt(
			LoadingHistorySection, *SamplesKey, PreviousSamples, GGameUserSettingsIni);
		// Keep early samples responsive, then use an exponential moving average so
		// driver/content changes are learned without one outlier wrecking the bar.
		const float Blend = PreviousSamples < 4
			? 1.0f / static_cast<float>(PreviousSamples + 1)
			: 0.20f;
		const float NewAverage = FMath::Lerp(PreviousAverage, CompletedSeconds, Blend);
		GConfig->SetFloat(
			LoadingHistorySection, *AverageKey, NewAverage, GGameUserSettingsIni);
		GConfig->SetInt(
			LoadingHistorySection, *SamplesKey, PreviousSamples + 1, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (FAsyncLoadingScreenModule::IsAvailable())
	{
		FAsyncLoadingScreenModule::Get().StopLoadingScreen();
	}
	else
	{
		GetMoviePlayer()->StopMovie();
	}
}


float UAsyncLoadingScreenLibrary::GetStrategicMapDisplayScale(const FVector2D& ViewSize, const FVector2D& SourceSize, const FVector4& GameRect, bool bAnchorToRight) const
{
 if (ViewSize.X <= 0.0f || ViewSize.Y <= 0.0f || SourceSize.X <= 0.0f || SourceSize.Y <= 0.0f || GameRect.Z <= 0.0f || GameRect.W <= 0.0f)
  return 0.0f;
 const float RequiredWidth = bAnchorToRight ? SourceSize.X - GameRect.X : GameRect.X + GameRect.Z;
 const float FillScale = FMath::Max(ViewSize.X / SourceSize.X, ViewSize.Y / (GameRect.W + 240.0f));
 const float UncroppedScale = FMath::Min(ViewSize.X / RequiredWidth, ViewSize.Y / GameRect.W);
 return FMath::Min(FillScale, UncroppedScale);
}

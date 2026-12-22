/************************************************************************************
 *																					*
 * Copyright (C) 2020 Truong Bui.													*
 * Website:	https://github.com/truong-bui/AsyncLoadingScreen						*
 * Licensed under the MIT License. See 'LICENSE' file for full license information. *
 *																					*
 ************************************************************************************/

#include "AsyncLoadingScreen.h"
#include "MoviePlayer.h"
#include "LoadingScreenSettings.h"
#include "SCenterLayout.h"
#include "SClassicLayout.h"
#include "SLetterboxLayout.h"
#include "SSidebarLayout.h"
#include "SDualSidebarLayout.h"
#include "SStrategicMapLayout.h"
#include "Framework/Application/SlateApplication.h"
#include "AsyncLoadingScreenLibrary.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/FeedbackContext.h"
#include "Misc/SlowTask.h"
#include "Misc/CoreDelegates.h"

DEFINE_LOG_CATEGORY(LogAsyncLoadingScreen);

#define LOCTEXT_NAMESPACE "FAsyncLoadingScreenModule"

void FAsyncLoadingScreenModule::StartupModule()
{
	if (IsRunningDedicatedServer() || !FSlateApplication::IsInitialized())
	{
		return;
	}

	if (IsMoviePlayerEnabled())
	{
		GetMoviePlayer()->OnPrepareLoadingScreen().AddRaw(this, &FAsyncLoadingScreenModule::PreSetupLoadingScreen);
	}

	FSlateApplication::Get().OnPreShutdown().AddRaw(this, &FAsyncLoadingScreenModule::StopLoadingScreen);
#if WITH_EDITOR
	FCoreUObjectDelegates::PreLoadMapWithContext.AddRaw(this, &FAsyncLoadingScreenModule::HandleEditorPreLoadMap);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddRaw(this, &FAsyncLoadingScreenModule::HandleEditorPostLoadMap);
#endif

	bIsStartupLoadingScreen = true;
	SetupLoadingScreen(GetDefault<ULoadingScreenSettings>()->StartupLoadingScreen);
}

void FAsyncLoadingScreenModule::ShutdownModule()
{
	if (!IsRunningDedicatedServer() && IsMoviePlayerEnabled())
	{
		GetMoviePlayer()->OnPrepareLoadingScreen().RemoveAll(this);
	}

	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnPreShutdown().RemoveAll(this);
	}

#if WITH_EDITOR
	FCoreUObjectDelegates::PreLoadMapWithContext.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
#endif
	StopLoadingScreen();
}

bool FAsyncLoadingScreenModule::IsGameModule() const
{
	return true;
}

void FAsyncLoadingScreenModule::PreSetupLoadingScreen()
{
	if (!UAsyncLoadingScreenLibrary::GetIsEnableLoadingScreen() || RuntimeLoadingScreenWidget)
	{
		return;
	}

	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	bIsStartupLoadingScreen = false;
	SetupLoadingScreen(Settings->DefaultLoadingScreen);
}

void FAsyncLoadingScreenModule::StartLoadingScreen(
	UGameViewportClient* TargetViewport)
{
	if (!UAsyncLoadingScreenLibrary::GetIsEnableLoadingScreen()
		|| !UAsyncLoadingScreenLibrary::IsStrategicMapLoadingScreenEnabled()
		|| !FSlateApplication::IsInitialized()
		|| RuntimeLoadingScreenWidget)
	{
		return;
	}

	if (!TargetViewport && GEngine)
	{
		TargetViewport = GEngine->GameViewport;
	}

	const TSharedPtr<SWindow> Owner = TargetViewport ? TargetViewport->GetWindow() : nullptr;
	if (!Owner || !Owner->GetNativeWindow() || GSlateLoadingThreadId != 0)
	{
		return;
	}

	FSlateApplication& Slate = FSlateApplication::Get();
	FSlateRenderer& Renderer = *Slate.GetRenderer();
	const FSlateRect OwnerRect = Owner->GetClientRectInScreen();
	const TSharedPtr<SViewport> Viewport = TargetViewport->GetGameViewportWidget();
	const FSlateRect ViewportRect = Viewport
		? Viewport->GetTickSpaceGeometry().GetLayoutBoundingRect()
		: OwnerRect;
	const FSlateRect Rect = ViewportRect.GetSize().GetMin() > 0.0f ? ViewportRect : OwnerRect;
	const TSharedRef<SWindow> Window = SNew(SWindow)
		.Type(EWindowType::Normal)
		.CreateTitleBar(false)
		.UseOSWindowBorder(false)
		.AutoCenter(EAutoCenter::None)
		.SaneWindowPlacement(false)
		.SizingRule(ESizingRule::FixedSize)
		.ScreenPosition(Rect.GetTopLeft())
		.ClientSize(Rect.GetSize());

	const TSharedRef<FGenericWindowDefinition> Definition = MakeShared<FGenericWindowDefinition>();
	Definition->Type = EWindowType::Normal;
	Definition->ActivationPolicy = EWindowActivationPolicy::Never;
	Definition->XDesiredPositionOnScreen = Rect.Left;
	Definition->YDesiredPositionOnScreen = Rect.Top;
	Definition->WidthDesiredOnScreen = Rect.Right - Rect.Left;
	Definition->HeightDesiredOnScreen = Rect.Bottom - Rect.Top;
	Definition->Opacity = 1.0f;

	const TSharedPtr<GenericApplication> PlatformApplication = Slate.GetPlatformApplication();
	const TSharedRef<FGenericWindow> NativeWindow = PlatformApplication->MakeWindow();
	Window->SetNativeWindow(NativeWindow);
	PlatformApplication->InitializeWindow(NativeWindow, Definition, Owner->GetNativeWindow(), false);
	Window->SetCachedScreenPosition(Rect.GetTopLeft());
	Window->SetCachedSize(Rect.GetSize());
	Renderer.CreateViewport(Window);

	bIsStartupLoadingScreen = false;
	UAsyncLoadingScreenLibrary::BeginLoadingProgressTracking();
	Window->SetContent(SNew(SStrategicMapLayout, GetDefault<ULoadingScreenSettings>()->DefaultLoadingScreen));
	const FDelegateHandle OwnerClosing = Slate.OnWindowBeingDestroyed().AddLambda(
		[this, OwnerWindow = Owner.Get()](const SWindow& ClosingWindow)
		{
			if (&ClosingWindow == OwnerWindow)
			{
				StopLoadingScreen();
			}
		});
	const FDelegateHandle OwnerResized = Slate.OnRegularWindowMovedOrResized().AddLambda(
		[Window, OwnerWindow = Owner.Get(), Insets = FMargin(Rect.Left - OwnerRect.Left, Rect.Top - OwnerRect.Top,
			OwnerRect.Right - Rect.Right, OwnerRect.Bottom - Rect.Bottom), &Renderer](TSharedRef<SWindow> ChangedWindow)
		{
			if (&ChangedWindow.Get() == OwnerWindow)
			{
				FScopeLock Lock(Renderer.GetResourceCriticalSection());
				FSlateRect UpdatedRect = ChangedWindow->GetClientRectInScreen();
				UpdatedRect.Left += Insets.Left;
				UpdatedRect.Top += Insets.Top;
				UpdatedRect.Right -= Insets.Right;
				UpdatedRect.Bottom -= Insets.Bottom;
				Window->ReshapeWindow(UpdatedRect);
				Renderer.RequestResize(Window, FMath::RoundToInt(UpdatedRect.Right - UpdatedRect.Left),
					FMath::RoundToInt(UpdatedRect.Bottom - UpdatedRect.Top));
			}
		});

	const TSharedRef<FEventRef> Stop = MakeShared<FEventRef>(EEventMode::ManualReset);
	const TSharedRef<FThread> DrawingThread = MakeShared<FThread>(TEXT("StrategicLoadingSlate"), [Window, Stop, &Slate]
	{
		FTaskTagScope SlateThreadScope(ETaskTag::ESlateThread);
		FPlatformAtomics::InterlockedExchange(reinterpret_cast<volatile int32*>(&GSlateLoadingThreadId),
			FPlatformTLS::GetCurrentThreadId());
		double FrameStart;
		do
		{
			FrameStart = FPlatformTime::Seconds();
			TRACE_CPUPROFILER_EVENT_SCOPE(StrategicLoadingDraw);
			Slate.ForceRedrawWindow(Window);
		}
		while (!(*Stop)->Wait(FTimespan::FromSeconds(FMath::Max(0.0,
			FrameStart + 1.0 / 60.0 - FPlatformTime::Seconds()))));
		FPlatformAtomics::InterlockedExchange(reinterpret_cast<volatile int32*>(&GSlateLoadingThreadId), 0);
	}, TPri_AboveNormal);

	struct FLoadingScreenLifetime
	{
		explicit FLoadingScreenLifetime(TUniqueFunction<void()> InRelease)
			: Release(MoveTemp(InRelease))
		{
		}

		~FLoadingScreenLifetime()
		{
			Release();
		}

		TUniqueFunction<void()> Release;
	};

	const auto Lifetime = MakeShared<FLoadingScreenLifetime>(
		[Window, Stop, DrawingThread, OwnerClosing, OwnerResized, &Slate, &Renderer]
		{
			(*Stop)->Trigger();
			DrawingThread->Join();
			Slate.OnWindowBeingDestroyed().Remove(OwnerClosing);
			Slate.OnRegularWindowMovedOrResized().Remove(OwnerResized);
			Window->HideWindow();
			Renderer.OnWindowDestroyed(Window);
			Window->GetNativeWindow()->Destroy();
		});
	RuntimeLoadingScreenWidget = TSharedPtr<SWidget>(Lifetime, &Window.Get());
	FCoreDelegates::OnAsyncLoadingFlushUpdate.AddRaw(this, &FAsyncLoadingScreenModule::HandleLoadingFlushUpdate);
	NativeWindow->Show();
}

void FAsyncLoadingScreenModule::StopLoadingScreen()
{
	FCoreDelegates::OnAsyncLoadingFlushUpdate.RemoveAll(this);
	RuntimeLoadingScreenWidget.Reset();
	if (IsMoviePlayerEnabled())
	{
		GetMoviePlayer()->StopMovie();
	}
}

#if WITH_EDITOR
void FAsyncLoadingScreenModule::HandleEditorPreLoadMap(
	const FWorldContext& WorldContext,
	const FString& MapName)
{
	(void)MapName;
	if (WorldContext.WorldType == EWorldType::PIE)
	{
		StartLoadingScreen(WorldContext.GameViewport);
	}
}

void FAsyncLoadingScreenModule::HandleEditorPostLoadMap(UWorld* LoadedWorld)
{
	if (!LoadedWorld || LoadedWorld->WorldType == EWorldType::PIE)
		{
				FCoreDelegates::OnAsyncLoadingFlushUpdate.RemoveAll(this);
				if ( !UAsyncLoadingScreenLibrary::IsWaitingForGameplayReady())
	{
		HideEditorLoadingScreen();
	} } 
}

void FAsyncLoadingScreenModule::ShowEditorLoadingScreen(
	UGameViewportClient* TargetViewport)
{
	if (!GIsEditor || !FSlateApplication::IsInitialized())
	{
		return;
	}

	TArray<UGameViewportClient*> Viewports;
	if (TargetViewport)
	{
		Viewports.Add(TargetViewport);
	}
	else if (GEngine)
	{
		for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
		{
			if (WorldContext.WorldType == EWorldType::PIE
				&& WorldContext.GameViewport)
			{
				Viewports.AddUnique(WorldContext.GameViewport);
			}
		}
	 }
	
		if (!FCoreDelegates::OnAsyncLoadingFlushUpdate.IsBoundToObject(this))
		{
			FCoreDelegates::OnAsyncLoadingFlushUpdate.AddRaw(
				this, &FAsyncLoadingScreenModule::HandleLoadingFlushUpdate); }

	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	for (UGameViewportClient* Viewport : Viewports)
	{
		if (!Viewport || EditorLoadingScreenWidgets.Contains(Viewport))
		{
			continue;
		}

		TSharedRef<SWidget> LoadingWidget =
			SNew(SStrategicMapLayout, Settings->DefaultLoadingScreen);
		Viewport->AddViewportWidgetContent(LoadingWidget, MAX_int32);
		EditorLoadingScreenWidgets.Add(Viewport, LoadingWidget);
		UE_LOG(
			LogAsyncLoadingScreen,
			Display,
			TEXT("Showing strategic loading screen in PIE viewport %s."),
			*GetNameSafe(Viewport));
	}
}

void FAsyncLoadingScreenModule::HideEditorLoadingScreen()
{
	for (const TPair<TWeakObjectPtr<UGameViewportClient>, TSharedPtr<SWidget>>& Pair
		: EditorLoadingScreenWidgets)
	{
		if (UGameViewportClient* Viewport = Pair.Key.Get();
			Viewport && Pair.Value.IsValid())
		{
			Viewport->RemoveViewportWidgetContent(Pair.Value.ToSharedRef());
		}
	}
	 FCoreDelegates::OnAsyncLoadingFlushUpdate.RemoveAll(this); EditorLoadingScreenWidgets.Reset();
}
#endif

void FAsyncLoadingScreenModule::SetupLoadingScreen(const FALoadingScreenSettings& LoadingScreenSettings)
{
	TArray<FString> MoviesList = LoadingScreenSettings.MoviePaths;

	// Shuffle the movies list
	if (LoadingScreenSettings.bShuffle == true)
	{
		ShuffleMovies(MoviesList);
	}
		
	if (LoadingScreenSettings.bSetDisplayMovieIndexManually == true)
	{
		MoviesList.Empty();

		// Show specific movie if valid otherwise show original movies list
		if (LoadingScreenSettings.MoviePaths.IsValidIndex(UAsyncLoadingScreenLibrary::GetDisplayMovieIndex()))
		{
			MoviesList.Add(LoadingScreenSettings.MoviePaths[UAsyncLoadingScreenLibrary::GetDisplayMovieIndex()]);
		}
		else
		{
			MoviesList = LoadingScreenSettings.MoviePaths;
		}
	}

	FLoadingScreenAttributes LoadingScreen;
	LoadingScreen.MinimumLoadingScreenDisplayTime = LoadingScreenSettings.MinimumLoadingScreenDisplayTime;
	LoadingScreen.bAutoCompleteWhenLoadingCompletes = LoadingScreenSettings.bAutoCompleteWhenLoadingCompletes;
	LoadingScreen.bMoviesAreSkippable = LoadingScreenSettings.bMoviesAreSkippable;
	LoadingScreen.bWaitForManualStop = LoadingScreenSettings.bWaitForManualStop;
	LoadingScreen.bAllowInEarlyStartup = LoadingScreenSettings.bAllowInEarlyStartup;
	LoadingScreen.bAllowEngineTick = LoadingScreenSettings.bAllowEngineTick;
	LoadingScreen.MoviePaths = MoviesList;
	LoadingScreen.PlaybackType = LoadingScreenSettings.PlaybackType;

	if (LoadingScreenSettings.bShowWidgetOverlay)
	{
		if (LoadingScreenSettings.bAllowInEarlyStartup)
		{
			// Early startup loading screens must not reference UObjects (settings textures/fonts), so the overlay cannot be used with them
			UE_LOG(LogAsyncLoadingScreen, Warning, TEXT("bShowWidgetOverlay is ignored because bAllowInEarlyStartup is enabled; early startup loading screens cannot contain UObjects. Only movies will be displayed."));
		}
		else
		{
			const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();

			if (UAsyncLoadingScreenLibrary::IsStrategicMapLoadingScreenEnabled())
			{
				LoadingScreen.WidgetLoadingScreen = SNew(SStrategicMapLayout, LoadingScreenSettings);
			}
			else switch (LoadingScreenSettings.Layout)
			{
			case EAsyncLoadingScreenLayout::ALSL_Classic:
				LoadingScreen.WidgetLoadingScreen = SNew(SClassicLayout, LoadingScreenSettings, Settings->Classic);
				break;
			case EAsyncLoadingScreenLayout::ALSL_Center:
				LoadingScreen.WidgetLoadingScreen = SNew(SCenterLayout, LoadingScreenSettings, Settings->Center);
				break;
			case EAsyncLoadingScreenLayout::ALSL_Letterbox:
				LoadingScreen.WidgetLoadingScreen = SNew(SLetterboxLayout, LoadingScreenSettings, Settings->Letterbox);
				break;
			case EAsyncLoadingScreenLayout::ALSL_Sidebar:
				LoadingScreen.WidgetLoadingScreen = SNew(SSidebarLayout, LoadingScreenSettings, Settings->Sidebar);
				break;
			case EAsyncLoadingScreenLayout::ALSL_DualSidebar:
				LoadingScreen.WidgetLoadingScreen = SNew(SDualSidebarLayout, LoadingScreenSettings, Settings->DualSidebar);
				break;
			}
		}
	}

	GetMoviePlayer()->SetupLoadingScreen(LoadingScreen);
}

void FAsyncLoadingScreenModule::ShuffleMovies(TArray<FString>& MoviesList)
{
	if (MoviesList.Num() > 0)
	{
		int32 LastIndex = MoviesList.Num() - 1;
		for (int32 i = 0; i <= LastIndex; ++i)
		{
			int32 Index = FMath::RandRange(i, LastIndex);
			if (i != Index)
			{
				MoviesList.Swap(i, Index);
			}
		}
	}
}


#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FAsyncLoadingScreenModule, AsyncLoadingScreen)

void FAsyncLoadingScreenModule::HandleLoadingFlushUpdate()
{
	static double LastUpdate = 0.0;
	const double Now = FPlatformTime::Seconds();
	if (Now - LastUpdate < 1.0 / 30.0)
	{
		return;
	}
	LastUpdate = Now;

	if (UAsyncLoadingScreenLibrary::GetReportedLoadingProgress() <= 0.70f)
	{
		if (GWarn && !GWarn->GetScopeStack().IsEmpty())
		{
			const FSlowTaskStack& Work = GWarn->GetScopeStack();
			UAsyncLoadingScreenLibrary::UpdateLoadingProgress(
				Work.Last()->GetCurrentMessage(),
				FText::Format(NSLOCTEXT("AsyncLoadingScreen", "LoadingStageProgress", "本阶段进度：{0}"),
					FText::AsPercent(Work.GetProgressFraction(Work.Num() - 1))),
				0.70f * Work.GetProgressFraction(0));
		}
		else
		{
			const int32 PendingPackages = GetNumAsyncPackages();
			UAsyncLoadingScreenLibrary::UpdateLoadingProgress(
				NSLOCTEXT("AsyncLoadingScreen", "LoadingMapPackages", "正在载入战区地图"),
				PendingPackages > 0
					? FText::Format(NSLOCTEXT("AsyncLoadingScreen", "LoadingPackagesRemaining", "剩余资源包：{0}"),
						FText::AsNumber(PendingPackages))
					: NSLOCTEXT("AsyncLoadingScreen", "LoadingRealWork", "正在读取地图包与依赖资源"),
				0.0f);
		}
	}
}

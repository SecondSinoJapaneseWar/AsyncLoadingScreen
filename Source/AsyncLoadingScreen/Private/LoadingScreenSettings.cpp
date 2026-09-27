/************************************************************************************
 *																					*
 * Copyright (C) 2020 Truong Bui.													*
 * Website:	https://github.com/truong-bui/AsyncLoadingScreen						*
 * Licensed under the MIT License. See 'LICENSE' file for full license information. *
 *																					*
 ************************************************************************************/

#include "LoadingScreenSettings.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Font.h"

#define LOCTEXT_NAMESPACE "AsyncLoadingScreen"

FLoadingWidgetSettings::FLoadingWidgetSettings() : LoadingText(LOCTEXT("Loading", "LOADING")) {}


ULoadingScreenSettings::ULoadingScreenSettings(const FObjectInitializer& Initializer) : Super(Initializer)
{
	StartupLoadingScreen.TipWidget.TipWrapAt = 1000.0f;
	StartupLoadingScreen.bShowWidgetOverlay = false;
	DefaultLoadingScreen.TipWidget.TipWrapAt = 1000.0f;
	// Set default font
	if (!IsRunningDedicatedServer())
	{
		static ConstructorHelpers::FObjectFinder<UFont> RobotoFontObj(TEXT("/Engine/EngineFonts/Roboto"));
		StartupLoadingScreen.TipWidget.Appearance.Font = FSlateFontInfo(RobotoFontObj.Object, 20, FName("Normal"));
		DefaultLoadingScreen.TipWidget.Appearance.Font = FSlateFontInfo(RobotoFontObj.Object, 20, FName("Normal"));
		StartupLoadingScreen.LoadingWidget.Appearance.Font = FSlateFontInfo(RobotoFontObj.Object, 32, FName("Bold"));
		DefaultLoadingScreen.LoadingWidget.Appearance.Font = FSlateFontInfo(RobotoFontObj.Object, 32, FName("Bold"));
		StartupLoadingScreen.LoadingCompleteTextSettings.Appearance.Font = FSlateFontInfo(RobotoFontObj.Object, 24, FName("Normal"));
		DefaultLoadingScreen.LoadingCompleteTextSettings.Appearance.Font = FSlateFontInfo(RobotoFontObj.Object, 24, FName("Normal"));
	}
}

#undef LOCTEXT_NAMESPACE



void ULoadingScreenSettings::SetReadableFont(const FSlateFontInfo& Font)
{
	StartupLoadingScreen.LoadingWidget.Appearance.Font = Font;
	StartupLoadingScreen.TipWidget.Appearance.Font = Font;
	StartupLoadingScreen.LoadingCompleteTextSettings.Appearance.Font = Font;
	DefaultLoadingScreen.LoadingWidget.Appearance.Font = Font;
	DefaultLoadingScreen.TipWidget.Appearance.Font = Font;
	DefaultLoadingScreen.LoadingCompleteTextSettings.Appearance.Font = Font;
}

FSlateFontInfo ULoadingScreenSettings::GetReadableFont(bool bHeading) const
{
	FSlateFontInfo Font = DefaultLoadingScreen.LoadingWidget.Appearance.Font;
	if (bHeading)
	
		Font.Size = FMath::RoundToInt(Font.Size * 1.15f);
		
	return Font;
}

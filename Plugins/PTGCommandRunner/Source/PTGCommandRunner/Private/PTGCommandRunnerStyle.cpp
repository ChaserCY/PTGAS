// Copyright Epic Games, Inc. All Rights Reserved.

#include "PTGCommandRunnerStyle.h"
#include "PTGCommandRunner.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/SlateStyleRegistry.h"
#include "Slate/SlateGameResources.h"
#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyleMacros.h"

#define RootToContentDir Style->RootToContentDir

TSharedPtr<FSlateStyleSet> FPTGCommandRunnerStyle::StyleInstance = nullptr;

void FPTGCommandRunnerStyle::Initialize()
{
	if (!StyleInstance.IsValid())
	{
		StyleInstance = Create();
		FSlateStyleRegistry::RegisterSlateStyle(*StyleInstance);
	}
}

void FPTGCommandRunnerStyle::Shutdown()
{
	FSlateStyleRegistry::UnRegisterSlateStyle(*StyleInstance);
	ensure(StyleInstance.IsUnique());
	StyleInstance.Reset();
}

FName FPTGCommandRunnerStyle::GetStyleSetName()
{
	static FName StyleSetName(TEXT("PTGCommandRunnerStyle"));
	return StyleSetName;
}


const FVector2D Icon16x16(16.0f, 16.0f);
const FVector2D Icon20x20(20.0f, 20.0f);

TSharedRef< FSlateStyleSet > FPTGCommandRunnerStyle::Create()
{
	TSharedRef< FSlateStyleSet > Style = MakeShareable(new FSlateStyleSet("PTGCommandRunnerStyle"));
	Style->SetContentRoot(IPluginManager::Get().FindPlugin("PTGCommandRunner")->GetBaseDir() / TEXT("Resources"));

	Style->Set("PTGCommandRunner.PluginAction", new IMAGE_BRUSH(TEXT("Icon128"), Icon20x20));
	return Style;
}

void FPTGCommandRunnerStyle::ReloadTextures()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().GetRenderer()->ReloadTextureResources();
	}
}

const ISlateStyle& FPTGCommandRunnerStyle::Get()
{
	return *StyleInstance;
}

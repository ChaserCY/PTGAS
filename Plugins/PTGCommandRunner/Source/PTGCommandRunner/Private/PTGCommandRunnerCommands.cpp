// Copyright Epic Games, Inc. All Rights Reserved.

#include "PTGCommandRunnerCommands.h"

#define LOCTEXT_NAMESPACE "FPTGCommandRunnerModule"

void FPTGCommandRunnerCommands::RegisterCommands()
{
	UI_COMMAND(PluginAction, "PTGCommandRunner", "Execute PTGCommandRunner action", EUserInterfaceActionType::Button, FInputChord());
}

#undef LOCTEXT_NAMESPACE

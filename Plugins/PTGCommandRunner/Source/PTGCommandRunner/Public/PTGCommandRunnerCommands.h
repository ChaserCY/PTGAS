// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Framework/Commands/Commands.h"
#include "PTGCommandRunnerStyle.h"

class FPTGCommandRunnerCommands : public TCommands<FPTGCommandRunnerCommands>
{
public:

	FPTGCommandRunnerCommands()
		: TCommands<FPTGCommandRunnerCommands>(TEXT("PTGCommandRunner"), NSLOCTEXT("Contexts", "PTGCommandRunner", "PTGCommandRunner Plugin"), NAME_None, FPTGCommandRunnerStyle::GetStyleSetName())
	{
	}

	// TCommands<> interface
	virtual void RegisterCommands() override;

public:
	TSharedPtr< FUICommandInfo > PluginAction;
};

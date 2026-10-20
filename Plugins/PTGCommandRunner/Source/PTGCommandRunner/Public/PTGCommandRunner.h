// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Misc/MonitoredProcess.h"
#include "Modules/ModuleManager.h"

class FToolBarBuilder;
class FMenuBuilder;

class FPTGCommandRunnerModule : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	
	/** 绑定到工具栏按钮. */
	void PluginButtonClicked();
	
private:

	void RegisterMenus();
	
	void HandleOutput(FString Output);
	
	void HandleCompleted(int32 ReturnCode);
	
	/** 编辑器右下角弹提示 */
	void ShowNotification(const FString& Message, bool bSuccess);
	
	TSharedPtr<FMonitoredProcess> Runner;
	
	double StartTime = 0.0;
	
	TSharedPtr<class FUICommandList> PluginCommands;
};

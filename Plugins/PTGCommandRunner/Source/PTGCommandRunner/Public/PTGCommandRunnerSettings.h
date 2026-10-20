// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "PTGCommandRunnerSettings.generated.h"

/**
 * 项目设置——>插件->PTG Command Runner
 * 在这里填要执行的命令行命令，按钮点击一下就执行
 */
UCLASS(config = Editor, defaultconfig, meta = (DisplayName = "PTG Command Runner"))
class PTGCOMMANDRUNNER_API UPTGCommandRunnerSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UPROPERTY(Config, EditAnywhere, Category = "Command", meta = (DisplayName = "Command", Tooltip = "直接写cmd命令，插件用cmd.exe执行"))
	FString Command;
	
	UPROPERTY(Config, EditAnywhere, Category = "Command", meta = (DisplayName = "Workng Directory", Tooltip = "留空则使用项目根目录"))
	FString WorkingDirectory;
	
	/** 执行前切到 UTF-8 代码页，解决中文输出乱码 */
	UPROPERTY(config, EditAnywhere, Category = "Command",
		meta = (DisplayName = "Force UTF-8 Output", ToolTip = "开启后命令前会加 chcp 65001"))
	bool bForceUtf8Output = true;
	
	/** 执行时把 Output Log 叫到前台 */
	UPROPERTY(config, EditAnywhere, Category = "Command",
		meta = (DisplayName = "Focus Output Log"))
	bool bFocusOutputLog = true;

	//父类基类，定义当前插件显示在"项目设置"的哪个分类下
	virtual FName GetCategoryName() const override;
	
};

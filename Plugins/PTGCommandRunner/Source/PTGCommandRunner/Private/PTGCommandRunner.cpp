// Copyright Epic Games, Inc. All Rights Reserved.

#include "PTGCommandRunner.h"
#include "PTGCommandRunnerStyle.h"
#include "PTGCommandRunnerCommands.h"
#include "PTGCommandRunnerSettings.h"

#include "Async/Async.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Widgets/Notifications/SNotificationList.h"

static const FName PTGCommandRunnerTabName("PTGCommandRunner");

#define LOCTEXT_NAMESPACE "FPTGCommandRunnerModule"

DEFINE_LOG_CATEGORY_STATIC(LogPTGCommand, Log, All);

void FPTGCommandRunnerModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	
	FPTGCommandRunnerStyle::Initialize();
	FPTGCommandRunnerStyle::ReloadTextures();

	FPTGCommandRunnerCommands::Register();
	
	PluginCommands = MakeShareable(new FUICommandList);

	PluginCommands->MapAction(
		FPTGCommandRunnerCommands::Get().PluginAction,
		FExecuteAction::CreateRaw(this, &FPTGCommandRunnerModule::PluginButtonClicked),
		FCanExecuteAction());

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FPTGCommandRunnerModule::RegisterMenus));
}

void FPTGCommandRunnerModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.

	UToolMenus::UnRegisterStartupCallback(this);

	UToolMenus::UnregisterOwner(this);

	if (Runner.IsValid())
	{
		//调用Cancel方法取消进程
		Runner->Cancel(true);
		//置空Runner指针，避免内存泄漏
		Runner.Reset();
	}
	
	FPTGCommandRunnerStyle::Shutdown();

	FPTGCommandRunnerCommands::Unregister();
}

void FPTGCommandRunnerModule::PluginButtonClicked()
{
	const UPTGCommandRunnerSettings* Settings = GetDefault<UPTGCommandRunnerSettings>();
	
	//FString自带函数TrimStartAndEnd()用于去掉字符串首尾的空格字符
	const FString Command = Settings->Command.TrimStartAndEnd();
	if (Command.IsEmpty())
	{
		UE_LOG(LogPTGCommand, Warning, TEXT("[PTG] 命令为空：项目设置 → 插件 → PTG Command Runner"));
		ShowNotification(TEXT("请先在 项目设置 → 插件 → PTG Command Runner 里填写命令"), false);
		return;
	}
	
	if (Runner.IsValid()&&Runner->Update())
	{
		UE_LOG(LogPTGCommand, Warning, TEXT("[PTG] 上一条命令还没结束：%s"), *Runner->GetCommandline());
		ShowNotification(TEXT("上一条命令还在执行，稍等"), false);
		return;
	}
	
	FString WorkingDir = Settings->WorkingDirectory.TrimStartAndEnd();
	if (WorkingDir.IsEmpty())
	{
		WorkingDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	}
	
	const FString InnerCommand = Settings->bForceUtf8Output
		? FString::Printf(TEXT("chcp 65001>nul & %s"), *Command)
		: Command;
	
	const FString Params = FString::Printf(TEXT("/c %s"), *InnerCommand);
	
	Runner = MakeShared<FMonitoredProcess>(
		TEXT("cmd.exe"),
		Params,
		WorkingDir,
		/*bHidden=*/true,
		/*bCreatePipes=*/true);
	
	Runner->OnOutput().BindRaw(this, &FPTGCommandRunnerModule::HandleOutput);
	Runner->OnCompleted().BindRaw(this, &FPTGCommandRunnerModule::HandleCompleted);

	UE_LOG(LogPTGCommand, Log, TEXT("========== [PTG] 开始执行 =========="));
	UE_LOG(LogPTGCommand, Log, TEXT("[PTG] 命令：%s"), *Command);
	UE_LOG(LogPTGCommand, Log, TEXT("[PTG] 目录：%s"), *WorkingDir);

	if (Settings->bFocusOutputLog)
	{
		if (TSharedPtr<FGlobalTabmanager> Tabmanager = FGlobalTabmanager::Get())
		{
			Tabmanager->TryInvokeTab(FTabId(FName(TEXT("OutputLog"))));
		}
	}
	
	StartTime = FPlatformTime::Seconds();
	
	//启动了子进程，并且判断是否成功启动
	if (!Runner->Launch())
	{
		UE_LOG(LogPTGCommand, Error, TEXT("[PTG] 启动失败，检查命令和工作目录：%s"), *Params);
		ShowNotification(TEXT("命令启动失败，详见 Output Log"), false);
		Runner.Reset();
	}
}

void FPTGCommandRunnerModule::HandleOutput(FString Output)
{
	// 监控线程里回调，不要在这里碰 UI
	UE_LOG(LogPTGCommand, Log, TEXT("[PTG] %s"), *Output);
}

void FPTGCommandRunnerModule::HandleCompleted(int32 ReturnCode)
{
	const double Elapsed = FPlatformTime::Seconds() - StartTime;

	// 监控线程 → 切回主线程再动 UI 和进程对象
	AsyncTask(ENamedThreads::GameThread, [this, ReturnCode, Elapsed]()
	{
		if (ReturnCode == 0)
		{
			UE_LOG(LogPTGCommand, Display, TEXT("========== [PTG] 执行成功 (ExitCode=0)，耗时 %.2f 秒 =========="), Elapsed);
			ShowNotification(FString::Printf(TEXT("命令执行成功（%.2f 秒）"), Elapsed), true);
		}
		else
		{
			UE_LOG(LogPTGCommand, Error, TEXT("========== [PTG] 执行失败 (ExitCode=%d)，耗时 %.2f 秒 =========="), ReturnCode, Elapsed);
			ShowNotification(FString::Printf(TEXT("命令执行失败（ExitCode=%d），详见 Output Log"), ReturnCode), false);
		}

		Runner.Reset();
	});
}

void FPTGCommandRunnerModule::ShowNotification(const FString& Message, bool bSuccess)
{
		FNotificationInfo Info(FText::FromString(Message));
		Info.bFireAndForget = true;
		Info.FadeOutDuration = 2.0f;
		Info.ExpireDuration = 4.0f;
		Info.bUseSuccessFailIcons = true;

		TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info);
		if (Item.IsValid())
		{
			Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
		}
}


void FPTGCommandRunnerModule::RegisterMenus()
{
	// Owner will be used for cleanup in call to UToolMenus::UnregisterOwner
	FToolMenuOwnerScoped OwnerScoped(this);

	{
		UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
		{
			FToolMenuSection& Section = Menu->FindOrAddSection("WindowLayout");
			Section.AddMenuEntryWithCommandList(FPTGCommandRunnerCommands::Get().PluginAction, PluginCommands);
		}
	}

	{
		UToolMenu* ToolbarMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar");
		{
			FToolMenuSection& Section = ToolbarMenu->FindOrAddSection("PluginTools");
			{
				FToolMenuEntry& Entry = Section.AddEntry(FToolMenuEntry::InitToolBarButton(FPTGCommandRunnerCommands::Get().PluginAction));
				Entry.SetCommandList(PluginCommands);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FPTGCommandRunnerModule, PTGCommandRunner)
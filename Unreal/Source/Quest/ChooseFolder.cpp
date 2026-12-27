#include "Standalone.h"
#include "HAL/PlatformApplicationMisc.h"

// Unreal's own folder dialog is missing from a player's build. It also leaves
// out hidden folders on a Mac, which is what the terminal's .quest is there.
#if PLATFORM_MAC
#include "Apple/ScopeAutoreleasePool.h"
#include "Mac/CocoaThread.h"

bool QuestStandalone::ChooseFolder(const FString &Title, const FString &Start, FString &Picked)
{
    const FString Found = MainThreadReturn<FString>(^{
        SCOPED_AUTORELEASE_POOL;
        NSOpenPanel *Panel = [NSOpenPanel openPanel];
        Panel.canChooseFiles = NO;
        Panel.canChooseDirectories = YES;
        Panel.allowsMultipleSelection = NO;
        Panel.showsHiddenFiles = YES;
        Panel.message = Title.GetNSString();
        Panel.directoryURL = [NSURL fileURLWithPath:Start.GetNSString() isDirectory:YES];
        FString Path;
        if ([Panel runModal] == NSModalResponseOK && Panel.URL)
            Path = FString(Panel.URL.path);
        [Panel close];
        return Path;
    });
    if (Found.IsEmpty())
        return false;
    Picked = Found;
    return true;
}
#elif PLATFORM_WINDOWS
#include "Microsoft/COMPointer.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <shlobj.h>
#include "Windows/HideWindowsPlatformTypes.h"

bool QuestStandalone::ChooseFolder(const FString &Title, const FString &Start, FString &Picked)
{
    // The same calls as DesktopPlatformWindows.cpp.
    TComPtr<IFileOpenDialog> Dialog;
    if (FAILED(::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dialog))))
        return false;
    ::DWORD Options = 0;
    Dialog->GetOptions(&Options);
    Dialog->SetOptions(Options | FOS_PICKFOLDERS | FOS_FORCESHOWHIDDEN);
    Dialog->SetTitle(*Title);
    const FString Folder = Start.Replace(TEXT("/"), TEXT("\\"));
    TComPtr<IShellItem> First, Result;
    if (SUCCEEDED(::SHCreateItemFromParsingName(*Folder, nullptr, IID_PPV_ARGS(&First))))
        Dialog->SetFolder(First);
    PWSTR Path = nullptr;
    if (FAILED(Dialog->Show(::GetActiveWindow())) || FAILED(Dialog->GetResult(&Result)) ||
        FAILED(Result->GetDisplayName(SIGDN_FILESYSPATH, &Path)))
        return false;
    Picked = Path;
    ::CoTaskMemFree(Path);
    return !Picked.IsEmpty();
}
#elif PLATFORM_LINUX && WITH_EDITOR
#include "DesktopPlatformModule.h"
#include "IDesktopPlatform.h"

bool QuestStandalone::ChooseFolder(const FString &Title, const FString &Start, FString &Picked)
{
    IDesktopPlatform *Browser = FDesktopPlatformModule::Get();
    return Browser && Browser->OpenDirectoryDialog(nullptr, Title, Start, Picked);
}
#endif

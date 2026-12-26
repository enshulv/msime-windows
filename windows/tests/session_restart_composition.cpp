// A new Server session must not leave a composition behind whose letters the Server no longer has.
#include "../src/Composition/InlinePreview.h"
#include "../src/IPC/LocalResetText.h"
#include "../src/Key/DeferredKeyFailurePolicy.h"
#include "../src/Key/OfflineCommitPolicy.h"
#include "../src/Thread/ThreadFocusDeparturePolicy.h"
#include <cstdint>
#include <iostream>
#include <string>

using TfEditCookie = unsigned long;
using HRESULT = long;
using UINT = unsigned;
using BOOL = int;
using WPARAM = std::uintptr_t;
using LPARAM = std::intptr_t;
using HWND = void *;
using HANDLE = void *;
using DWORD = unsigned long;
constexpr BOOL FALSE = 0;
constexpr BOOL TRUE = 1;
constexpr HRESULT S_OK = 0;
constexpr HRESULT S_FALSE = 1;
#define FAILED(hr) ((hr) < 0)

struct ITfContext
{
};

namespace GlobalSettings
{
namespace TsfPreeditStyle
{
constexpr const char *Raw = "raw";
constexpr const char *Empty = "empty";
} // namespace TsfPreeditStyle
std::string style = TsfPreeditStyle::Raw;
const std::string &getTsfPreeditStyle()
{
    return style;
}
} // namespace GlobalSettings

namespace GlobalIme
{
std::wstring word_for_creating_word;
}

struct CStringRange
{
    std::wstring text;
    void Set(const wchar_t *value, size_t length)
    {
        text.assign(value, length);
    }
    const wchar_t *c_str() const
    {
        return text.c_str();
    }
};

struct Engine
{
    std::wstring buffer;
    Engine &GetKeystrokeBuffer()
    {
        return *this;
    }
    size_t GetVirtualKeyLength() const
    {
        return buffer.size();
    }
    std::wstring ToWString() const
    {
        return buffer;
    }
};

struct FocusState
{
    bool resetPending = false;
    UINT resetToken = 0;
    LocalResetText resetText = LocalResetText::Discard;
    bool IsLocalResetPending() const
    {
        return resetPending;
    }
    UINT LocalResetToken() const
    {
        return resetToken;
    }
    bool LocalResetKeepsTypedText() const
    {
        return resetText == LocalResetText::Keep;
    }
    void DiscardTypedTextOnLocalReset()
    {
        resetText = LocalResetText::Discard;
    }
    bool CompleteLocalReset(UINT token)
    {
        resetPending = resetPending && token != resetToken;
        return !resetPending;
    }
};

enum
{
    FUNCTION_NONE,
    FUNCTION_INPUT,
    FUNCTION_CANCEL,
    FUNCTION_CONVERT,
    FUNCTION_LANGUAGE_SWITCH_MODE,
};
struct _KEYSTROKE_STATE
{
    int Category = 0;
    int Function = FUNCTION_NONE;
};
constexpr std::uint64_t FANY_IME_NO_REQUEST_ID = 0;

FocusState *boundFocusSession = nullptr;
UINT nextResetToken = 0;
UINT BeginNamedpipeLocalSessionReset(LocalResetText text)
{
    boundFocusSession->resetPending = true;
    boundFocusSession->resetText = text;
    return boundFocusSession->resetToken = ++nextResetToken;
}

namespace Global
{
HWND msgWndHandle = nullptr;
}
constexpr unsigned WM_IpcSessionDirty = 1;
constexpr int IPC_SESSION_DIRTY_RESYNC = 1;
HANDLE hFromServerPipe = nullptr;
void RequireNamedpipeFocusActivation()
{
}
void ClosePipeHandleIfValid(HANDLE &)
{
}
void ResetNamedpipeReplyState()
{
}
bool IsNamedpipeFocusStateOwner(const void *)
{
    return true;
}
bool IsWindow(HWND window)
{
    return window != nullptr;
}
UINT postedResetToken = 0;
int PostMessage(HWND, unsigned, WPARAM token, LPARAM)
{
    postedResetToken = static_cast<UINT>(token);
    return 1;
}
int SendMessage(HWND, unsigned, WPARAM, LPARAM)
{
    return 0;
}
DWORD GetWindowThreadProcessId(HWND, DWORD *)
{
    return 1;
}
DWORD GetCurrentThreadId()
{
    return 1;
}
template <typename... Args> void DebugTsfIssue47(Args &&...)
{
}
const wchar_t *DeferredKeyFailureKindName(DeferredKeyFailureKind)
{
    return L"";
}
const wchar_t *DeferredKeyFailureReasonName(DeferredKeyFailureReason)
{
    return L"";
}
void MarkNamedpipeSessionDirty(LocalResetText text = LocalResetText::Keep);
bool MarkNamedpipeSessionDirtyForOwner(const void *owner, LocalResetText text);

struct QueuedKey
{
    WPARAM wParam = 0;
    wchar_t translatedWch = 0;
    _KEYSTROKE_STATE keyState;
    std::uint64_t focusGeneration = 0;
};

struct CMetasequoiaIME
{
    bool composing = true;
    bool offline = false;
    InlinePreview _inlinePreview = InlinePreview::None;
    FocusState _focus;
    UINT _localResyncResetToken = 0;
    Engine engine;
    Engine *_pCompositionProcessorEngine = &engine;
    std::wstring document;
    HWND _msgWndHandle = &document;
    bool _serverUnavailableFallbackActive = false;
    bool _backspaceHoldArmed = false;
    bool _hasDeferredKeyInFlight = false;
    std::uint64_t _deferredKeyReplayToken = 0;
    std::uint64_t _deferredKeyFocusGeneration = 0;
    QueuedKey _deferredKeyInFlight;

    CMetasequoiaIME()
    {
        boundFocusSession = &_focus;
        Global::msgWndHandle = &document;
        postedResetToken = 0;
    }
    void _ClearDeferredKeyDowns()
    {
        _hasDeferredKeyInFlight = false;
    }
    void _ArmEmptyDeferredProjection()
    {
    }
    void _TryLeaveServerUnavailableFallback()
    {
    }
    void _CompleteDeferredKeyReplay(std::uint64_t)
    {
    }
    void RunPostedReset()
    {
        ITfContext context;
        _RequestLocalSessionReset(&context, postedResetToken);
    }
    void FailKey(int function, DeferredKeyFailureReason reason)
    {
        _hasDeferredKeyInFlight = true;
        _deferredKeyReplayToken = 1;
        _deferredKeyInFlight.keyState.Function = function;
        _FailDeferredKey(1, reason);
        RunPostedReset();
    }

    bool _IsComposing() const
    {
        return composing;
    }
    bool _IsServerUnavailableFallbackActive() const
    {
        return offline;
    }
    void _RequestLocalSessionReset(ITfContext *context, UINT token)
    {
        _RequestCompositionResetEditSession(context, _KEYSTROKE_STATE{}, token);
    }
    HRESULT _RequestKeepTypedTextEditSession(ITfContext *context, UINT)
    {
        _HandleKeepTypedTextAndEndComposition(1, context);
        return 0;
    }
    HRESULT _InvokeKeyHandler(ITfContext *, int, wchar_t, int, const _KEYSTROKE_STATE &, std::uint64_t, std::wstring,
                              UINT)
    {
        document.clear();
        composing = false;
        return 0;
    }
    std::wstring _ApplyCharacterWidthForCommit(const std::wstring &text)
    {
        return text;
    }
    HRESULT _SetCompositionTextAndSelection(TfEditCookie, ITfContext *, CStringRange *range)
    {
        document = range->text;
        return 0;
    }
    void _DebugCompositionRecovery(const wchar_t *, HRESULT)
    {
    }
    void _DeleteCandidateList(BOOL, ITfContext *)
    {
        engine.buffer.clear();
    }
    void _ClearCreatingWordState()
    {
        GlobalIme::word_for_creating_word.clear();
    }
    void _TerminateComposition(TfEditCookie, ITfContext *, BOOL discardPreview)
    {
        if (discardPreview && _inlinePreview != InlinePreview::None)
        {
            document.clear();
        }
        composing = false;
    }

    void _ResetSessionAfterFailure(DeferredKeyFailureKind kind);
    void _FailDeferredKey(std::uint64_t replayToken, DeferredKeyFailureReason reason);
    bool _RequestLocalResync();
    bool _EndCompositionBeforeSessionRestart();
    HRESULT _RequestCompositionResetEditSession(ITfContext *pContext, const _KEYSTROKE_STATE &keyState,
                                                UINT resetToken);
    void _HandleKeepTypedTextAndEndComposition(TfEditCookie ec, ITfContext *pContext);
};

#include "session_restart_source.h"

int failures = 0;
void Expect(bool ok, const char *what)
{
    if (!ok)
    {
        std::cerr << "FAILED: " << what << '\n';
        ++failures;
    }
}

void Type(CMetasequoiaIME &ime, const std::wstring &shown)
{
    GlobalSettings::style = GlobalSettings::TsfPreeditStyle::Raw;
    GlobalIme::word_for_creating_word.clear();
    ime.engine.buffer = L"nihao";
    ime.document = shown;
}

int main()
{
    {
        CMetasequoiaIME ime;
        Type(ime, L"ni'hao");
        ime._inlinePreview = InlinePreview::Spelling;
        Expect(ime._EndCompositionBeforeSessionRestart() && !ime.composing && ime.document == L"ni'hao",
               "the shown spelling stays, discard-on-blur preview included, and the composition ends");
        Expect(ime.engine.buffer.empty(), "the next letters start a fresh spelling");
    }
    {
        CMetasequoiaIME ime;
        Type(ime, L"");
        GlobalSettings::style = GlobalSettings::TsfPreeditStyle::Empty;
        GlobalIme::word_for_creating_word = L"\x4F60";
        ime.engine.buffer = L"hao";
        ime._EndCompositionBeforeSessionRestart();
        Expect(ime.document == L"\x4F60hao", "a hidden preedit writes the chosen words and the spelling");
        Expect(GlobalIme::word_for_creating_word.empty(), "the chosen words do not follow into the next composition");
    }
    {
        CMetasequoiaIME ime;
        Type(ime, L"ni'hao");
        ime._inlinePreview = InlinePreview::Spelling;
        ime.FailKey(FUNCTION_CONVERT, DeferredKeyFailureReason::DeliveryAmbiguous);
        Expect(!ime.composing && ime.document == L"ni'hao" && ime.engine.buffer.empty(),
               "an unanswered commit keeps the typed text and ends the composition");
    }
    {
        CMetasequoiaIME ime;
        Type(ime, L"");
        GlobalSettings::style = GlobalSettings::TsfPreeditStyle::Empty;
        ime._ResetSessionAfterFailure(DeferredKeyFailureKind::Transport);
        ime.RunPostedReset();
        Expect(!ime.composing && ime.document == L"nihao", "a broken pipe writes a hidden spelling once");
    }
    {
        CMetasequoiaIME ime;
        Type(ime, L"nihao");
        MarkNamedpipeSessionDirty();
        ime.FailKey(FUNCTION_CANCEL, DeferredKeyFailureReason::TransportBroken);
        Expect(!ime.composing && ime.document.empty(), "Escape still deletes when the pipe breaks under it");
    }
    {
        CMetasequoiaIME ime;
        Type(ime, L"nihao");
        ime.FailKey(FUNCTION_INPUT, DeferredKeyFailureReason::HostEditRejected);
        Expect(!ime.composing && ime.document.empty(), "a resync still cancels");
    }
    {
        CMetasequoiaIME ime;
        Type(ime, L"heard");
        ime._inlinePreview = InlinePreview::Voice;
        ime._ResetSessionAfterFailure(DeferredKeyFailureKind::Transport);
        ime.RunPostedReset();
        Expect(!ime.composing && ime.document.empty(), "a voice preview is still removed");
    }
    for (int left = 0; left < 3; ++left)
    {
        CMetasequoiaIME ime;
        Type(ime, L"nihao");
        ime.offline = left == 0;
        ime._inlinePreview = left == 1 ? InlinePreview::Voice : InlinePreview::None;
        ime._focus.resetPending = left == 2;
        Expect(!ime._EndCompositionBeforeSessionRestart() && ime.composing,
               "offline spelling, voice previews and pending resets are left alone");
    }
    constexpr unsigned long kOwn = 7;
    struct Departure
    {
        unsigned long foreground;
        unsigned long focus;
        bool claimed;
        bool cancelsPreview;
        bool lost;
    };
    for (const Departure &departure :
         {Departure{kOwn, kOwn, false, false, false}, Departure{kOwn, 0, true, false, true},
          Departure{kOwn + 1, kOwn, false, true, true}, Departure{0, 0, false, false, true},
          Departure{kOwn, kOwn + 1, false, false, true}})
    {
        ThreadFocusDeparture leaving;
        Expect(leaving.Note(departure.foreground, departure.focus, kOwn) == departure.cancelsPreview,
               "only a named other process cancels a preview");
        Expect(leaving.TakeServerCopyLost(departure.claimed) == departure.lost,
               "another process, an unnamed foreground, focus in another process or another claim loses the copy");
        Expect(!leaving.TakeServerCopyLost(false), "one departure ends one composition");
    }
    return failures == 0 ? 0 : 1;
}

// A new Server session must not leave a composition behind whose letters the Server no longer has.
#include "../src/Composition/InlinePreview.h"
#include "../src/Key/OfflineCommitPolicy.h"
#include "../src/Thread/ThreadFocusDeparturePolicy.h"
#include <iostream>
#include <string>

using TfEditCookie = unsigned long;
using HRESULT = long;
using UINT = unsigned;
using BOOL = int;
constexpr BOOL FALSE = 0;
constexpr BOOL TRUE = 1;
#define FAILED(hr) ((hr) < 0)

struct ITfContext
{
};

using DWORD = unsigned long;
using HWND = void *;
DWORD foregroundProcess = 0;
constexpr DWORD kOwnProcess = 7;
HWND GetForegroundWindow()
{
    return foregroundProcess == 0 ? nullptr : &foregroundProcess;
}
DWORD GetWindowThreadProcessId(HWND, DWORD *processId)
{
    *processId = foregroundProcess;
    return 1;
}
DWORD GetCurrentProcessId()
{
    return kOwnProcess;
}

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

struct Buffer
{
    std::wstring text;
    std::wstring ToWString() const
    {
        return text;
    }
};

struct Engine
{
    Buffer buffer;
    Buffer &GetKeystrokeBuffer()
    {
        return buffer;
    }
};

struct FocusState
{
    bool resetPending = false;
    bool IsLocalResetPending() const
    {
        return resetPending;
    }
};

UINT nextResetToken = 0;
UINT BeginNamedpipeLocalSessionReset()
{
    return ++nextResetToken;
}

struct CMetasequoiaIME
{
    bool composing = true;
    bool offline = false;
    InlinePreview _inlinePreview = InlinePreview::None;
    FocusState _focus;
    UINT _localResyncResetToken = 0;
    UINT _keepTextResetToken = 0;
    UINT requestedReset = 0;
    Engine engine;
    Engine *_pCompositionProcessorEngine = &engine;
    std::wstring document;
    bool removedPreview = false;
    bool _foregroundLeftProcess = false;

    bool _IsComposing() const
    {
        return composing;
    }
    bool _IsServerUnavailableFallbackActive() const
    {
        return offline;
    }
    void _RequestLocalSessionReset(ITfContext *, UINT token)
    {
        requestedReset = token;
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
        engine.buffer.text.clear();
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
            removedPreview = true;
        }
        composing = false;
    }

    void _EndCompositionBeforeSessionRestart();
    void _HandleKeepTypedTextAndEndComposition(TfEditCookie ec, ITfContext *pContext);
    bool _NoteThreadFocusDeparture();
    void _SettleThreadFocusDeparture();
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

CMetasequoiaIME Typed(const std::wstring &shown)
{
    GlobalSettings::style = GlobalSettings::TsfPreeditStyle::Raw;
    GlobalIme::word_for_creating_word.clear();
    CMetasequoiaIME ime;
    ime.engine.buffer.text = L"nihao";
    ime.document = shown;
    return ime;
}

void Restart(CMetasequoiaIME &ime)
{
    ITfContext context;
    ime._EndCompositionBeforeSessionRestart();
    if (ime.requestedReset != 0 && ime.requestedReset == ime._keepTextResetToken)
        ime._HandleKeepTypedTextAndEndComposition(1, &context);
}

int main()
{
    {
        CMetasequoiaIME ime = Typed(L"ni'hao");
        Restart(ime);
        Expect(!ime.composing && ime.document == L"ni'hao", "the shown spelling stays and the composition ends");
        Expect(ime.engine.buffer.text.empty(), "the next letters start a fresh spelling");
    }
    {
        CMetasequoiaIME ime = Typed(L"");
        GlobalSettings::style = GlobalSettings::TsfPreeditStyle::Empty;
        GlobalIme::word_for_creating_word = L"\x4F60";
        ime.engine.buffer.text = L"hao";
        Restart(ime);
        Expect(ime.document == L"\x4F60hao", "a hidden preedit writes the chosen words and the spelling");
        Expect(GlobalIme::word_for_creating_word.empty(), "the chosen words do not follow into the next composition");
    }
    {
        CMetasequoiaIME ime = Typed(L"nihao");
        ime._inlinePreview = InlinePreview::Spelling;
        Restart(ime);
        Expect(ime.document == L"nihao" && !ime.removedPreview, "a restart is not leaving the field");
    }
    {
        CMetasequoiaIME ime = Typed(L"nihao");
        ime.offline = true;
        Restart(ime);
        Expect(ime.composing && ime.requestedReset == 0, "offline spelling keeps composing");
    }
    {
        CMetasequoiaIME ime = Typed(L"voice");
        ime._inlinePreview = InlinePreview::Voice;
        Restart(ime);
        Expect(ime.composing && ime.requestedReset == 0, "a voice preview is left alone");
    }
    {
        CMetasequoiaIME ime = Typed(L"nihao");
        ime._focus.resetPending = true;
        Restart(ime);
        Expect(ime.requestedReset == 0, "a pending reset is not replaced");
    }
    for (const DWORD stayed : {DWORD{0}, kOwnProcess})
    {
        CMetasequoiaIME ime = Typed(L"nihao");
        foregroundProcess = stayed;
        ime._NoteThreadFocusDeparture();
        ime._SettleThreadFocusDeparture();
        Expect(ime.requestedReset == 0, "an auxiliary window or no foreground window keeps composing");
    }
    {
        CMetasequoiaIME ime = Typed(L"nihao");
        foregroundProcess = kOwnProcess + 1;
        ime._NoteThreadFocusDeparture();
        Expect(ime.requestedReset == 0, "nothing changes while the user is away");
        foregroundProcess = kOwnProcess;
        ime._SettleThreadFocusDeparture();
        Expect(ime.requestedReset != 0, "coming back from another process ends the composition");
        ime.requestedReset = 0;
        ime._SettleThreadFocusDeparture();
        Expect(ime.requestedReset == 0, "one departure ends one composition");
    }
    return failures == 0 ? 0 : 1;
}

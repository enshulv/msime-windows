#include <windows.h>

#include <algorithm>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

using TfEditCookie = DWORD;
constexpr DWORD TF_DEFAULT_SELECTION = static_cast<DWORD>(-1);
constexpr DWORD TF_ANCHOR_START = 0;
constexpr DWORD TF_SS_TRANSITORY = 4;

struct TF_STATUS
{
    DWORD dwStaticFlags;
};

struct ITfRange
{
    std::wstring text;
    bool exposesText = true;
    int reads = 0;
    LONG shifted = 0;

    HRESULT Clone(ITfRange **clone)
    {
        *clone = this;
        return S_OK;
    }
    HRESULT Collapse(TfEditCookie, DWORD)
    {
        return S_OK;
    }
    void Release()
    {
    }
};

struct TF_SELECTION
{
    ITfRange *range;
};

struct ITfContext
{
    ITfRange caret;
    bool transitory = false;

    HRESULT GetStatus(TF_STATUS *status)
    {
        status->dwStaticFlags = transitory ? TF_SS_TRANSITORY : 0;
        return S_OK;
    }
    HRESULT GetSelection(TfEditCookie, DWORD, ULONG, TF_SELECTION *selection, ULONG *fetched)
    {
        selection->range = &caret;
        *fetched = 1;
        return S_OK;
    }
};

HRESULT SafeRangeShiftStart(ITfRange *range, TfEditCookie, LONG count, LONG *shifted)
{
    range->shifted = -(std::min)(-count, static_cast<LONG>(range->text.size()));
    *shifted = range->shifted;
    return S_OK;
}

HRESULT SafeRangeGetText(ITfRange *range, TfEditCookie, DWORD, WCHAR *buffer, ULONG count, ULONG *fetched)
{
    ++range->reads;
    *fetched = range->exposesText ? (std::min)(count, static_cast<ULONG>(-range->shifted)) : 0;
    range->text.copy(buffer, *fetched, range->text.size() + range->shifted);
    return S_OK;
}

namespace Global
{
bool locked = false;
bool LockKeepsAsciiPunctuation()
{
    return locked;
}
struct Mark
{
    WCHAR _Code;
    const WCHAR *_Punctuation;
};
constexpr Mark PunctuationTable[] = {{L',', L"，"}};
} // namespace Global

bool ResolveEnumerationCommaKey(WCHAR, bool *)
{
    return false;
}

struct Side
{
    WCHAR _Code;
    const WCHAR *_Punctuation;
};

struct CPunctuationPair
{
    Side _punctuation;
    const WCHAR *_pairPunctuation;
    BOOL _isPairToggle;
};

struct CPunctuationNestPair
{
    Side _punctuation_begin{L'<', L"《"};
    const WCHAR *_pairPunctuation_begin = L"〈";
    Side _punctuation_end{L'>', L"》"};
    const WCHAR *_pairPunctuation_end = L"〉";
    int _nestCount = 0;
    const void *_field = nullptr;
};

template <class T> struct List
{
    T item{};
    UINT size = 0;
    UINT Count() const
    {
        return size;
    }
    T *GetAt(UINT)
    {
        return &item;
    }
};

struct Engine
{
    List<CPunctuationPair> _PunctuationPair;
    List<CPunctuationNestPair> _PunctuationNestPair{{}, 1};

    const WCHAR *GetPunctuation(WCHAR wch);
    bool NestDepthNeedsContext(WCHAR wch);
    void FollowNestContext(const void *field, std::optional<std::wstring_view> textBefore, bool unreadable);
};

using CCompositionProcessorEngine = Engine;

struct ITfComposition
{
    HRESULT GetRange(ITfRange **)
    {
        return E_FAIL;
    }
};

struct Service
{
    Engine engine;
    Engine *_pCompositionProcessorEngine = &engine;
    ITfComposition *_pComposition = nullptr;

    bool _IsComposing()
    {
        return false;
    }
    int _GetPrecedingDocumentChars(TfEditCookie ec, ITfContext *pContext, WCHAR *buffer, int count, bool *readable);
    void _PrepareNestPunctuation(ITfContext *pContext, WCHAR wch, const TfEditCookie *ec, std::wstring_view pending);

    // One key the way the service handles it: prepare, resolve, and the host receives the mark.
    std::wstring Type(ITfContext &field, WCHAR wch, std::wstring_view pending = {})
    {
        const TfEditCookie ec = 0;
        _PrepareNestPunctuation(&field, wch, &ec, pending);
        std::wstring mark = engine.GetPunctuation(wch);
        field.caret.text += std::wstring(pending) + mark;
        return mark;
    }
};

#include "book_title_source.h"

namespace
{
int failures = 0;

void Require(bool condition, const char *scenario)
{
    if (!condition)
    {
        std::cerr << scenario << '\n';
        ++failures;
    }
}
} // namespace

int main()
{
    {
        Service service;
        ITfContext field;
        Require(service.Type(field, L'<') == L"《" && field.caret.reads == 0, "the first opening reads nothing");
        field.caret.text.clear();
        Require(service.Type(field, L'<') == L"《", "a deleted opening mark no longer counts");
        Require(service.Type(field, L'<') == L"〈", "inside an open title the inner mark is used");
        Require(service.Type(field, L'>') == L"〉" && service.Type(field, L'>') == L"》", "closings unwind in order");
    }
    {
        Service service;
        ITfContext first, second;
        service.Type(first, L'<');
        Require(service.Type(second, L'<') == L"《", "another field starts over");
    }
    {
        Service service;
        ITfContext field;
        service.Type(field, L'<');
        field.caret.text = L"《甲\r乙";
        Require(service.Type(field, L'<') == L"《", "a title left open in an earlier paragraph is ignored");
        field.caret.text = L"《甲》《乙〈丙〉";
        Require(service.Type(field, L'<') == L"〈" && service.Type(field, L'>') == L"〉" &&
                    service.Type(field, L'>') == L"》",
                "the depth comes from the text, not from the stale count");
        service.Type(field, L'<');
        field.caret.text = L"《" + std::wstring(300, L'甲');
        Require(service.Type(field, L'<') == L"《", "an opening beyond the look-behind is not searched for");
        field.caret.text.clear();
        Require(service.Type(field, L'<', L"《诗经") == L"〈", "the candidate committed with the key counts too");
    }
    for (const bool transitory : {true, false})
    {
        Service service;
        ITfContext first, second;
        first.transitory = second.transitory = transitory;
        first.caret.exposesText = second.caret.exposesText = false;
        service.Type(first, L'<');
        first.caret.text = L"x";
        Require(service.Type(first, L'<') == L"〈", "an unreadable field keeps counting");
        second.caret.text = L"x";
        Require(service.Type(second, L'<') == L"《", "an unreadable field forgets the count of another one");
        Require(!transitory || first.caret.reads + second.caret.reads == 0, "a transitory context is never read");
    }
    {
        Service service;
        ITfContext first, second;
        first.transitory = second.transitory = true;
        service.Type(first, L'<');
        service.Type(first, L'<');
        Require(service.Type(second, L'>') == L"》",
                "a closing in another unreadable field does not use the old depth");
    }
    {
        Service service;
        ITfContext first, second;
        service.Type(first, L'<');
        service.Type(first, L'<');
        Require(service.Type(second, L'>') == L"〉", "hosts that swap documents on each edit keep nested closings");
    }
    {
        Service service;
        ITfContext field;
        service.Type(field, L'<');
        Global::locked = true;
        const TfEditCookie ec = 0;
        field.caret.reads = 0;
        Require(!service.engine.NestDepthNeedsContext(L'<'), "locked ASCII punctuation needs no document");
        service._PrepareNestPunctuation(&field, L'<', &ec, {});
        Require(field.caret.reads == 0, "locked ASCII punctuation reads nothing");
        Global::locked = false;
    }
    return failures == 0 ? 0 : 1;
}

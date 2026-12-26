// A caret that leaves the composition drops what was typed as soon as TSF accepts the ending session.
#include "../src/Composition/InlinePreview.h"
#include <iostream>
#include <new>

using HRESULT = long;
using DWORD = unsigned long;
constexpr HRESULT S_OK = 0, E_FAIL = -1, E_OUTOFMEMORY = -2, TF_S_ASYNC = 0x40300;
constexpr DWORD TF_ES_ASYNCDONTCARE = 0, TF_ES_READWRITE = 0;
#define FAILED(hr) ((hr) < 0)
#define SUCCEEDED(hr) ((hr) >= 0)

struct ITfComposition
{
};
struct ITfContext;
struct CMetasequoiaIME;
struct CEndDetachedCompositionEditSession
{
    CEndDetachedCompositionEditSession(CMetasequoiaIME *, ITfContext *, ITfComposition *, bool)
    {
    }
    void Release()
    {
        delete this;
    }
};
struct ITfContext
{
    HRESULT answer;
    HRESULT RequestEditSession(DWORD, CEndDetachedCompositionEditSession *, DWORD, HRESULT *result)
    {
        *result = answer;
        return S_OK;
    }
};

struct CMetasequoiaIME
{
    ITfComposition composition;
    ITfComposition *_pComposition = &composition;
    InlinePreview _inlinePreview = InlinePreview::None;
    DWORD _tfClientId = 0;
    bool dropped = false;

    bool _IsCompositionCurrent(ITfComposition *expected) const
    {
        return _pComposition == expected;
    }
    HRESULT _EndComposition(ITfContext *)
    {
        return S_OK;
    }
    void _ForgetChineseAsciiSpacingMemory()
    {
    }
    void _DropComposition(ITfContext *)
    {
        dropped = true;
    }
    HRESULT _AbandonCompositionLeftByCaret(ITfContext *pContext);
};

#include "caret_leave_source.h"

int main()
{
    CMetasequoiaIME accepted, refused;
    ITfContext later{TF_S_ASYNC}, never{E_FAIL};
    accepted._AbandonCompositionLeftByCaret(&later);
    const HRESULT hr = refused._AbandonCompositionLeftByCaret(&never);
    if (!accepted.dropped || refused.dropped || !FAILED(hr))
    {
        std::cerr << "FAILED: an accepted session drops the typed input at once, a refused one changes nothing\n";
        return 1;
    }
    return 0;
}

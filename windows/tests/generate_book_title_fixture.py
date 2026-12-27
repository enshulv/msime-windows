import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
from fixture_source import extract_body

modes = Path(sys.argv[1]).read_text(encoding='utf-8-sig')
composition = Path(sys.argv[2]).read_text(encoding='utf-8-sig')

parts = []
for source, signature, marker in (
    (modes, 'const WCHAR *Engine::GetPunctuation(WCHAR wch)', 'CCompositionProcessorEngine::GetPunctuation('),
    (modes, 'bool Engine::NestDepthNeedsContext(WCHAR wch)', 'CCompositionProcessorEngine::NestDepthNeedsContext('),
    (modes, 'void Engine::FollowNestContext(const void *field, std::optional<std::wstring_view> textBefore, '
     'bool unreadable)', 'CCompositionProcessorEngine::FollowNestContext('),
    (composition, 'int Service::_GetPrecedingDocumentChars(TfEditCookie ec, ITfContext *pContext, WCHAR *buffer, '
     'int count, bool *readable)', 'CMetasequoiaIME::_GetPrecedingDocumentChars('),
    (composition, 'void Service::_PrepareNestPunctuation(ITfContext *pContext, WCHAR wch, const TfEditCookie *ec, '
     'std::wstring_view pending)', 'CMetasequoiaIME::_PrepareNestPunctuation('),
):
    parts.append(signature + '\n' + extract_body(source, marker))

Path(sys.argv[3]).write_text('\n\n'.join(parts) + '\n', encoding='utf-8')

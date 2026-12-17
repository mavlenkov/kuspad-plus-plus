#pragma once

// Port extension constants (stage 74, owner request): the built-in
// 1C:Enterprise (BSL / OneScript) language that exists only in this port.
// The id sits in the never-assigned gap of the original numbering — after
// IDM_LANG_STTXT (IDM_LANG + 95), long before IDM_LANG_EXTERNAL
// (IDM_LANG + 165) — so NOT ONE existing language id moves. Should upstream
// ever assign the slot, the collision is a port maintenance matter of the
// rebase, not user data: sessions store captions, not numbers.
// The langType mirrors that separation: the original enum ends below 100
// and the value is only ever compared, never used as an array index.

#include "../PowerEditor/src/menuCmdID.h"

#define IDM_LANG_BSL (IDM_LANG + 96)

inline constexpr int portBslLangType = 1000;

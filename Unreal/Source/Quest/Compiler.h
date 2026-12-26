#pragma once

// Included ahead of every file by Quest.Build.cs. Visual Studio warns about a few
// things that Clang on a Mac accepts, so code written there would fail only on
// Windows. None of them changes what the code does.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(disable : 4305) // .72 passed as a float
#pragma warning(disable : 4800) // I % 2 used as a bool
#endif

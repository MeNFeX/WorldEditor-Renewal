# Cython CRootLib (Ameria)

Proiectul face parte din **ameria.sln** (Premake). Nu exista SLN separat.

## Structura

```
srcs/client/CRootLib/Workplace/
  Root/           <- .py pentru cython (copiate din FoxFS)
  RootLib/        <- staging + cyTemp (generat la build)
  0_SyncFromFoxFS.bat
  BuildRootLib.bat
```

## Flags

`UserInterface/Locale_inc.h`:
```c
#define USE_CYTHON 0   // 1 dupa ce ai buildat CRootLib
```

## Workflow

1. Editezi Python in FoxFS **sau** rulezi `0_SyncFromFoxFS.bat` ca sa aduci in `Root/`
2. In VS: Build **CRootLib** (din ameria.sln)
3. Pui `USE_CYTHON 1` si rebuild **UserInterface**

Cerinte: `C:\Python27\python.exe` + VS C++ (x86).

from pathlib import Path
p=Path('src/dxgi_observer.cpp')
s=p.read_bytes().decode('utf-8-sig').replace('\r\n','\n')
def once(a,b):
 global s
 assert s.count(a)==1,a
 s=s.replace(a,b)
once('#include "context_census.h"','#include "context_census.h"\n#include "timing190.h"')
once('        if (is_present1 && origPresent1) {','''        struct PresentScope190 {
            bool real;
            ~PresentScope190(){if(real)timing190::presentEnd();}
        } scope190{!(presentFlags & DXGI_PRESENT_TEST)};
        if(scope190.real)timing190::presentBegin();
        if (is_present1 && origPresent1) {''')
once('        tbl->waitable.waitIfAllowed(','''        timing190::stamp(timing190::WaitIn);
        tbl->waitable.waitIfAllowed(''')
once('        if (justDisabled) {','        timing190::stamp(timing190::WaitOut);\n        if (justDisabled) {')
once('    edpe::PerfTracker::instance().onPresentEnd();\n    return result;', '''    edpe::PerfTracker::instance().onPresentEnd();
    if(!(flags & DXGI_PRESENT_TEST))timing190::stamp(timing190::Tail);
    return result;''')
Path('observer190.cpp').write_bytes(s.encode('utf-8-sig'))

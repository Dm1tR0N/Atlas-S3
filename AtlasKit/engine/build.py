from pathlib import Path as P
import re,sys,os,subprocess as sp,shutil,concurrent.futures as cf
dest=P(__file__).resolve().parent
tools=dest.parents[1]/'buildtools'
os.chdir(tools/'mp')
bin=tools/'data/packages/esp32/tools/esp-xs3/2302/bin'
cc=str(bin/'xtensa-esp32s3-elf-gcc.exe')
g=P('genhdr');g.mkdir(exist_ok=True)
P('mpconfigport.h').write_text('''#include "port/mpconfigport_common.h"
#define MICROPY_CONFIG_ROM_LEVEL MICROPY_CONFIG_ROM_LEVEL_CORE_FEATURES
#define MICROPY_ENABLE_COMPILER 1
#define MICROPY_ENABLE_GC 1
#define MICROPY_ENABLE_EXTERNAL_IMPORT 0
#define MICROPY_PY_SYS 0
#define MICROPY_PY_IO 0
#define MICROPY_PY_BUILTINS_INPUT 0
#define MICROPY_PY_BUILTINS_HELP 0
#define MICROPY_PY_BUILTINS_HELP_MODULES 0
#define MICROPY_PY_BUILTINS_STR_UNICODE 1
#define MICROPY_PY_BUILTINS_STR_SPLITLINES 1
#define MICROPY_FLOAT_IMPL MICROPY_FLOAT_IMPL_DOUBLE
#define MICROPY_LONGINT_IMPL MICROPY_LONGINT_IMPL_LONGLONG
#define MICROPY_STACK_CHECK 1
#define MICROPY_GCREGS_SETJMP 1
#define MICROPY_NLR_SETJMP 1
#define MICROPY_PY_MATH 1
#define MICROPY_PY_BUILTINS_EVAL_EXEC 0
#define MICROPY_ENABLE_SOURCE_LINE 1
#define MICROPY_PY_BUILTINS_COMPILE 0
extern void atlas_tick(void);
#define MICROPY_VM_HOOK_LOOP atlas_tick();
#define MICROPY_VM_HOOK_RETURN atlas_tick();
''')
flags=[cc,'-I.','-Iports/embed','-DNDEBUG','-mlongcalls','-ffunction-sections','-fdata-sections','-Os','-std=gnu11','-fno-strict-aliasing']
src=['py/'+x+'.c' for x in re.findall(r'(\w+)\.o',P('py/py.mk').read_text().split('PY_CORE_O_BASENAME =')[1].split('\n\t)')[0])]
src+=['shared/runtime/gchelper_generic.c','ports/embed/port/embed_util.c']
src=[s for s in src if P(s).exists()]
print(src[-3:])
def py(t,*a):return sp.check_output([sys.executable,'py/'+t+'.py',*a])
py('makeversionhdr',g/'mpversion.h')
pre=sp.check_output(flags+['-E','-DNO_QSTR',*src]).decode(errors='ignore')
for name,pattern,script in [('moduledefs',r'MP_REGISTER_(?:EXTENSIBLE_)?MODULE(?:_DELEGATION)?\(.*?,\s*.*?\);','makemoduledefs'),('root_pointers',r'MP_REGISTER_ROOT_POINTER\(.*?\);','make_root_pointers')]:
 p=g/(name+'.in');p.write_text('\n'.join(sorted(set(re.findall(pattern,pre))))+'\n')
 (g/(name+'.h')).write_bytes(py(script,p))
q=P('py/qstrdefs.h').read_text()+'\n'+'\n'.join('Q('+x+')' for x in sorted(set(re.findall(r'MP_QSTR_(\w+)',pre))))+'\n'
q=re.sub(r'^Q\(.*\)',r'"\g<0>"',q,flags=re.M)
q=sp.check_output(flags+['-E','-'],input=q.encode()).decode(errors='ignore')
(g/'q.in').write_text(re.sub(r'^"(Q\(.*\))"',r'\1',q,flags=re.M))
(g/'qstrdefs.generated.h').write_bytes(py('makeqstrdata',g/'q.in'))
P('atlas.c').write_text('''#include "py/runtime.h"
#include "py/stackctrl.h"
#include "port/micropython_embed.h"
extern int atlas_expired(void);
extern void atlas_output(const char *,size_t);
void mp_hal_stdout_tx_strn_cooked(const char *s,size_t n){atlas_output(s,n);}
void atlas_tick(void){if(atlas_expired())mp_raise_msg(&mp_type_RuntimeError,MP_ERROR_TEXT("Time limit"));}
void atlas_exec(const char *s,void *heap,size_t n){
 volatile int top=0;mp_embed_init(heap,n,(void*)&top);
 mp_stack_set_limit(20000);
 mp_embed_exec_str(s);mp_embed_deinit();
}
''')
def compile(s):
 o=str(g/(P(s).stem+'.o'))
 sp.run(flags+['-c',s,'-o',o],check=True)
 return o
with cf.ThreadPoolExecutor(5) as pool:objs=list(pool.map(compile,src+['atlas.c']))
sp.run([str(bin/'xtensa-esp32s3-elf-ar.exe'),'rcs',dest/'libatlasmp.a',*objs],check=True)


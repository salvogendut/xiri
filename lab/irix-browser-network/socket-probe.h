/* Freestanding IRIX o32 and n32 calls through irix-mmap-local/call.S. */
typedef unsigned int word;
struct reply { word value, second, error; };
extern void probe_call(word, const word *, struct reply *);
#define PTR(p) ((word)(unsigned long)(p))

static int
call(word n, word a, word b, word c, word d, word e)
{
	word args[6] = { a, b, c, d, e, 0 };
	struct reply ret;
	probe_call(n, args, &ret);
	return ret.error ? -(int)ret.value : (int)ret.value;
}

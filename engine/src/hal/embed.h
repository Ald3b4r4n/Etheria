// Um arquivo dentro do executável: name[] até name_end[].
#pragma once
#ifdef _WIN32
#define RODATA ".section .rdata,\"dr\"\n"
#define ENDDATA ".text\n"
#else
#define RODATA ".section .rodata\n"
#define ENDDATA ".text\n"
#endif
#define EMBED(name, file) \
	__asm__(RODATA ".global " #name "\n.balign 16\n" #name ":\n.incbin \"" file "\"\n.global " #name "_end\n" #name "_end:\n.byte 0\n.balign 16\n" ENDDATA); \
	extern "C" const unsigned char name[]; \
	extern "C" const unsigned char name##_end[];

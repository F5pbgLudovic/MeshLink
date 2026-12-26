/* MeshLink V1.00 : polices Barlow (OFL) et Lucide (ISC), incluses telles quelles */
#ifdef _WIN32
#define SECT ".section .rdata,\"dr\"\n"
#define BACK ".text\n"
#else
#define SECT ".section .rodata,\"a\"\n"
#define BACK ".text\n"
#endif
#define INC(name, file) __asm__(SECT ".balign 16\n.global " #name "\n" #name ":\n.incbin \"" FONT_DIR "/" file "\"\n" BACK)
INC(font_medium, "Barlow-Medium.ttf");
INC(font_semibold, "Barlow-SemiBold.ttf");
INC(font_icons, "lucide.ttf");

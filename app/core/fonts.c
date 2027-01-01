/* MeshLink : polices Barlow (OFL) et Lucide (ISC), incluses telles quelles ; smileys EmojiOne (CC BY 4.0) de 80 points, faits par _build/smileys/paquet.py, lus par rf_smile.c */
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
INC(rf_smileys, "smileys.bin");

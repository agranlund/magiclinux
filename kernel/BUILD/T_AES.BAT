..\bin\mas -v -I=..\inc -d=COUNTRY=1 ..\aes\aesmain.s -o=DE\aesmain.o
..\bin\mas -v -I=..\inc -d=MMX_YIELD=1 ..\aes\aesevt.s -o=INTERNAT\aesevt.o
..\bin\mas -v -I=..\inc -d=COUNTRY=1 ..\aes\aesfrm.s -o=DE\aesfrm.o
..\bin\aln -v -o DE\MAGICLIN.OS -c DE.INP
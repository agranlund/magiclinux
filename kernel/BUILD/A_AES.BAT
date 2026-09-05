: assemble all AES
..\bin\mas -v -I=..\inc -d=COUNTRY=1 ..\aes\aesmain.s -o=DE\aesmain.o
..\bin\mas -v -I=..\inc -d=COUNTRY=2 ..\aes\aesmain.s -o=FR\aesmain.o
..\bin\mas -v -I=..\inc -d=COUNTRY=3 ..\aes\aesmain.s -o=EN\aesmain.o

..\bin\mas -v -I=..\inc -d=MMX_YIELD=1 ..\aes\aesevt.s -o=INTERNAT\aesevt.o

..\bin\mas -v -I=..\inc -d=COUNTRY=1 ..\aes\aesfrm.s -o=DE\aesfrm.o
..\bin\mas -v -I=..\inc -d=COUNTRY=2 ..\aes\aesfrm.s -o=FR\aesfrm.o
..\bin\mas -v -I=..\inc -d=COUNTRY=3 ..\aes\aesfrm.s -o=EN\aesfrm.o

..\bin\mas -v -I=..\inc ..\aes\aesmen.s -o=INTERNAT\aesmen.o

..\bin\mas -v -I=..\inc ..\aes\aesobj.s -o=INTERNAT\aesobj.o

..\bin\mas -v -I=..\inc ..\aes\aeswin.s -o=INTERNAT\aeswin.o

..\bin\mas -v -I=..\inc ..\aes\aesgraf.s -o=INTERNAT\aesgraf.o

..\bin\mas -v -I=..\inc ..\aes\aesrsc.s -o=INTERNAT\aesrsc.o

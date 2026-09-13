..\bin\pasm -v -b -d=COUNTRY=1 -i=..\inc -i=..\bios.a -i=..\bios ..\bios.a\magibios.s -o=DE\magibios.o
..\bin\pasm -v -b -d=COUNTRY=2 -i=..\inc -i=..\bios.a -i=..\bios ..\bios.a\magibios.s -o=FR\magibios.o
..\bin\pasm -v -b -d=COUNTRY=3 -i=..\inc -i=..\bios.a -i=..\bios ..\bios.a\magibios.s -o=EN\magibios.o
goto end

..\bin\aln -v -o DE\MAGICLIN.OS -c DE.INP
..\bin\aln -v -o EN\MAGICLIN.OS -c EN.INP
..\bin\aln -v -o FR\MAGICLIN.OS -c FR.INP
:end

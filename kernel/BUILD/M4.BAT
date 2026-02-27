:..\bin\pasm -v -b -d=COUNTRY=1 -i=..\inc -i=..\hostbios ..\hostbios\hostbios.s -o=DE\hostbios.o
..\bin\pasm -v -b -d=COUNTRY=1 -i=..\inc -i=..\hostbios ..\hostbios\hostxfs3.s -o=INTERNAT\hostxfs3.o
..\bin\aln -v -o DE\MAGICLIN.OS -c DE3.INP
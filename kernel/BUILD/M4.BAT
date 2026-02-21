:..\bin\pasm -v -b -d=COUNTRY=1 -i=..\inc -i=..\hostbios ..\hostbios\hostbios.s -o=DE\hostbios.o
..\bin\pasm -v -b -d=COUNTRY=1 -i=..\inc -i=..\hostbios ..\hostbios\hostxfs4.s -o=INTERNAT\hostxfs4.o
..\bin\aln -v -o DE\MAGICLIN.OS -c DE4.INP
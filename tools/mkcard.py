# IC-705 DOOM -- Modified firmware by SP8RPA
# Copyright (C) 2026 SP8RPA
# SPDX-License-Identifier: GPL-3.0-or-later (with an additional term under section 7(b), see ADDITIONAL_TERMS.md)
# Buduje maly obraz karty: MBR + FAT32 (64 sektory/klaster), katalogi IC-705, DOOM, plik WAD z wpisami LFN.
import struct,sys
wad=open(sys.argv[1],'rb').read()
SPC=int(sys.argv[3]) if len(sys.argv)>3 else 64; PART=2048; RSVD=32; NFAT=2
nclus_need=(len(wad)+SPC*512-1)//(SPC*512)+8
total=PART+RSVD+NFAT*64+SPC*nclus_need
img=bytearray(total*512)
fatsz=64
# MBR
img[446+4]=0x0C; img[446+8:446+12]=struct.pack('<I',PART); img[446+12:446+16]=struct.pack('<I',total-PART)
img[510:512]=b'\x55\xaa'
b=PART*512
bpb=bytearray(512); bpb[0:3]=b'\xEB\x58\x90'; bpb[3:11]=b'MSWIN4.1'
struct.pack_into('<HBHBHHBHHHII',bpb,11,512,SPC,RSVD,NFAT,0,0,0xF8,0,63,255,PART,total-PART)
struct.pack_into('<IHHI',bpb,36,fatsz,0,0,2); bpb[82:90]=b'FAT32   '; bpb[510:512]=b'\x55\xaa'
img[b:b+512]=bpb
fat=[0x0FFFFFF8,0x0FFFFFFF]
def alloc(n):
    start=len(fat)
    for i in range(n): fat.append(start+i+1 if i<n-1 else 0x0FFFFFFF)
    return start
CL=SPC*512
data_lba=PART+RSVD+NFAT*fatsz
def wclus(c,blob):
    o=(data_lba+(c-2)*SPC)*512; img[o:o+len(blob)]=blob
def ent(name,attr,clus,size):
    return name.ljust(11).encode()[:11]+bytes([attr,0,0])+b'\0'*6+struct.pack('<H',clus>>16)+b'\0'*4+struct.pack('<HI',clus&0xffff,size)
def lfn(txt,seq,last,chk):
    u=txt.encode('utf-16le')+b'\0\0'; u=u.ljust(26,b'\xff')
    return bytes([seq|(0x40 if last else 0)])+u[0:10]+bytes([0x0F,0,chk])+u[10:22]+b'\0\0'+u[22:26]
def checksum(n):
    s=0
    for ch in n.ljust(11).encode(): s=(((s&1)<<7)|(s>>1))+ch & 0xff
    return s
root=alloc(1); ic=alloc(1); doom=alloc(1)
nwc=(len(wad)+CL-1)//CL; wc=alloc(nwc)
r=ent('NO NAME',0x08,0,0)+ent('IC-705',0x10,ic,0)+ent('DOOM',0x10,doom,0)+b'\xE5'+ent('SKASOWAN',0,0,0)[1:]+ent('README  TXT',0x20,0,5)
wclus(root,r)
short='FREEDO~1WAD'
d=ent('.',0x10,doom,0)+ent('..',0x10,0,0)+lfn('freedoom1.wad',1,True,checksum(short))+ent(short,0x20,wc,len(wad))
wclus(doom,d)
for i in range(nwc): wclus(wc+i,wad[i*CL:(i+1)*CL])
fb=b''.join(struct.pack('<I',x) for x in fat).ljust(fatsz*512,b'\0')
for k in range(NFAT): o=(PART+RSVD+k*fatsz)*512; img[o:o+len(fb)]=fb
open(sys.argv[2],'wb').write(img); print('obraz',len(img)//1024,'KB, klastrow pliku',nwc)

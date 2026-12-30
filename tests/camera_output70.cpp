// No executable mapping, process attachment, DLL injection or game code execution.
// Optional local validation reads the same AE image and data library as WofTests.
#include "CameraOutput.h"
#include <windows.h>
#include <fstream>
#include <vector>
#include <cstdio>
#include <cstring>
using wof::camera7::runFixture;

int wmain(int argc,wchar_t** argv){
    if(!runFixture())return 1;
    puts("E7.1 local vs world, delayed propagation, independent baseline, generation, lens ambiguity and ownership recovery passed.");
    puts("Camera placement scope: 10000 synthetic alternating offsets, restore, wall, scene, ADS, free camera and foreign write passed.");
    puts("E7.1.1 forwarding, slot guards, 10000 vehicle yields and returns passed.");
    if(argc==2)return wof::camera7::verifyVehicles(argv[1])?0:10;
    if(argc==1)return 0;
    if(argc!=3)return 2;
    std::ifstream file(argv[1],std::ios::binary);
    auto read=[&](std::size_t n,void* out,std::size_t bytes){
        return bool(file.seekg(n).read(static_cast<char*>(out),bytes));
    };
    IMAGE_DOS_HEADER mz{};
    IMAGE_NT_HEADERS64 pe{};
    if(!read(0,&mz,sizeof mz)||mz.e_lfanew<=0||mz.e_lfanew>0x1000||
       !read(mz.e_lfanew,&pe,sizeof pe)||pe.Signature!=IMAGE_NT_SIGNATURE||
       pe.OptionalHeader.SizeOfImage!=0x425a000||pe.FileHeader.TimeDateStamp!=0x6a727fcc)return 3;
    std::vector<unsigned char> image(pe.OptionalHeader.SizeOfImage);
    if(!read(0,image.data(),0x1000))return 4;
    for(unsigned i=0;i<pe.FileHeader.NumberOfSections;++i){
        IMAGE_SECTION_HEADER section{};
        if(!read(mz.e_lfanew+sizeof pe+sizeof section*i,&section,sizeof section))return 5;
        if(!section.SizeOfRawData)continue;
        if(std::size_t(section.VirtualAddress)+section.SizeOfRawData>image.size()||
           !read(section.PointerToRawData,image.data()+section.VirtualAddress,section.SizeOfRawData))return 6;
    }
    const auto base=std::uintptr_t(image.data()),va=std::uintptr_t(pe.OptionalHeader.ImageBase);
    if(!runFixture(base,va,argv[2]))return 7;
    puts("Camera PE and Address Library stock placement and collision bindings pass.");
    for(std::size_t off:{0x2522a88+11*8,0x2522a88+20*8,0x102cd50+0x3d8,0x102e8a0+0x38c,0x102f6a0}){
        image.at(off)^=1;
        if(runFixture(base,va,argv[2]))return 8;
        image.at(off)^=1;
    }
    puts("Foreign slot, placement and collision changes rejected. Live runtime NOT TESTED.");
    return 0;
}

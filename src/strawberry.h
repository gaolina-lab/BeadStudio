#pragma once
#include "pattern_processing.h"

// A real 0.1.1 pattern. Rebuild preview progress from the original indexed
// cells. There is deliberately no library ID or write to a user's work file.
inline Work strawberryMilk(bool complete=false){
    Work sample;
    auto &p=sample.pattern;
    p.name=QStringLiteral("草莓牛奶");
    p.w=24;p.h=32;
    p.palette=pattern_processing::beadPalette();
    const QByteArray key=".BPRpWwgGrYy";
    const char ids[]={0,15,19,29,18,1,2,45,43,28,34,35};
    const QByteArray rows=
        "........................" "........BBBBBBBB........"
        ".......BPPPPPPPPB......." ".......BPppppppPB......."
        ".......BPRPRPRPRB......." ".......BBBBBBBBBB......."
        "..y.....BWWWWWWB........" ".yWy....BWwWWWWB........"
        "..y.....BWwWWWWB.....y.." ".......BWWWWWWWWB...yWy."
        "......BWWWWWWWWWWB...y.." ".....BWWWWWWWWWWWWB....."
        "....BWWWWWWWgWWWWWWB...." "....BWWWWGgggGGWWWWB...."
        "....BPPPGgGGGggGPPPB...." "....BWPPPggggggPPPPB...."
        "....BPPPrrRrrRrrPPPB...." "....BPPrRrYrrYrRrPWB...."
        "....BPPrrBrrrrBrrPPB...." "....BPPrrBrrrrBrrPPB...."
        "....BPPPrpprrpprPPPB...." "....BPPPPrrBBrrPPPPB...."
        "....BWPPPPRrrRPPPPWB...." "....BPPPPPPRRPPPPPPB...."
        "....BPPPPPPPPPPPPPPB...." "....BWWWWWWWWWWWWWWB...."
        "....BWWWWWWWWWWWWWWB...." "....BWWWWWWWWWWWWWWB...."
        "....BWWWWWWWWWWWWWWB...." ".....BwwwwwwwwwwwwB....."
        "......BBBBBBBBBBBB......" "........................";
    for(char c:rows)p.target.append(ids[key.indexOf(c)]);
    Q_ASSERT(p.target.size()==p.w*p.h);
    sample.placed=p.target;
    sample.credited.resize(p.target.size());
    sample.heat.fill(0,p.target.size());
    for(int i=0;i<p.target.size();++i){
        const auto y=i/p.w,x=i%p.w;
        if(!complete&&(y>21||(y==21&&(x<9||x>=15))))sample.placed[i]=0;
        sample.credited.setBit(i,sample.placed.at(i)!=0);
    }
    return sample;
}

// Studio starter chart. Every feature, including the smile, highlights and
// blush, is a normal editable bead. Palette order also determines bin order.
inline Work milkStudio(bool complete=false){
    Work sample;
    auto& p=sample.pattern;
    p.name=QStringLiteral("草莓牛奶");
    p.w=25;p.h=34;
    p.palette=pattern_processing::beadPalette();
    constexpr QRgb pigments[]={
        0x682c0d,0xfff6e5,0xff8498,0xff493e,0x70d771,0x92d432,
        0xffda98,0x421e0c,0xffdfc8,0xffb2a1
    };
    for(int i=0;i<int(std::size(pigments));++i)p.palette[i+1]=QColor::fromRgb(pigments[i]);
    const QByteArray key=".BWPRGgYNCc";
    constexpr char rows[]=
        "........................."
        "........................."
        "........BBBBBBBBB........"
        "........PPPPPPPPP........"
        ".......BPPPPPPPPPB......."
        ".......BBBBBBBBBBB......."
        "........BWWWWWWWB........"
        "....W...BWWWWWWWB........"
        "...WYW..BWWWWWWWB........"
        "....W..BWWWWWWWWWB...W..."
        "......BWWWWWWWWWWWB.WYW.."
        ".....BWWWWWWWWWWWWWB.W..."
        ".....BWWWWWWGWWWWWWB....."
        ".....BWWWWgGGGgWWWWB....."
        ".....BPPPGgGGGgGPPPB....."
        ".....BPWPRGGRGGRPWPB....."
        ".....BWWRRNRRRNRRWWB....."
        ".....BPPWcRRRRRcWPPB....."
        ".....BPPPCRNRNRCPPPB....."
        ".....BPPPPRRNRRPPPPB....."
        ".....BPPPPRRRRRPPPPB....."
        ".....BPPPPPPPPPPPPPB....."
        ".....BPPPPPPPPPPPPPB....."
        ".....BPPPPPPPPPPPPPB....."
        ".....BWWWWWWWWWWWWWB....."
        ".....BWWWWWWWWWWWWWB....."
        ".....BWWWWWWWWWWWWWB....."
        ".....BWWWWWWWWWWWWWB....."
        ".....BWWWWWWWWWWWWWB....."
        ".....BWWWWWWWWWWWWWB....."
        "......BWWWWWWWWWWWB......"
        ".......BBBBBBBBBBB......."
        "........................."
        ".........................";
    static_assert(sizeof(rows)==25*34+1);
    p.target.resize(p.w*p.h);
    sample.placed.fill(0,p.target.size());
    sample.credited.resize(p.target.size());
    sample.heat.fill(0,p.target.size());
    for(int i=0;i<p.target.size();++i){
        const auto id=key.indexOf(rows[i]);
        Q_ASSERT(id>=0);
        p.target[i]=char(id);
        const int y=i/p.w;
        if(complete||y<20||(y==20&&rows[i]=='R'))sample.placed[i]=char(id);
        sample.credited.setBit(i,sample.placed.at(i)!=0);
    }
    return sample;
}

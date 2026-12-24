            unsigned columns=p->length/(Quarter/4);
            if(columns>64)columns/=4;
            for(unsigned i=0;i<columns;++i){
                int left=i*432/columns,right=(i+1)*432/columns;
                rect(20+left,102,right-left-1,64,i%2?cell:0xff1a1a1a);
            }
            unsigned lo=127,hi=0;
            for(unsigned t=0;t<8;++t)if(tracks()&(1u<<t))
                for(unsigned i=0;i<p->lanes[t].count;++i){const auto& n=p->lanes[t].notes[i];if(n.length){
                    if(n.gate.key<lo)lo=n.gate.key;
                    if(n.gate.key>hi)hi=n.gate.key;}}
            for(unsigned t=0;t<8;++t)if(tracks()&(1u<<t))for(unsigned i=0;i<p->lanes[t].count;++i){
                const auto& n=p->lanes[t].notes[i];if(!n.length)continue;
                int left=n.start*432/p->length;
                const U end=n.start+n.length;
                int right=(end>p->length?p->length:end)*432/p->length;
                int y=lo==hi?133:105+(hi-n.gate.key)*54/(hi-lo);
                U ink=t==origin?white:grey;
                rect(20+left,y,right>left?right-left:1,3,ink);
                if(end>p->length){
                    int tail=(end-p->length)*432/p->length;
                    rect(20,y,tail?tail:1,3,ink);
                }
            }
            if(preview.playing)rect(20+preview.phase*432/p->length,102,1,64,0xffe53640);

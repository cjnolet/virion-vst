#include "../mpc/Virion/src/ScopePaths.hpp"
#include <cassert>
#include <iostream>
#include <limits>
#include <sstream>

int main() {
    using namespace virion_scope_paths;
    size_t maximum=0;
    for(int first=0;first<levels;++first)for(int second=0;second<levels;++second) {
        const float packed=pack(float(first)/(levels-1),float(second)/(levels-1));
        assert(code(packed)==first*levels+second);
        const auto p=vertices(packed);
        std::string text;
        assert(format(packed,text) && text.size()<=31);
        maximum=std::max(maximum,text.size());
        std::istringstream input(text);int x,y;char line,close;
        // JUCE restoreFromString begins with an implicit move command; all
        // remaining commands and coordinate pairs must be separate tokens.
        input>>x>>y;assert(x==p[0].x && y==p[0].y);
        input>>line;assert(line=='l');
        for(size_t i=1;i<p.size();++i){input>>x>>y;assert(x==p[i].x && y==p[i].y);}
        input>>close;assert(close=='z');
        for(const auto point:p) {
            assert(point.x>=0 && point.x<=tileWidth*cacheScale);
            assert(point.y>=0 && point.y<=height*cacheScale);
        }
        const double area=double(p[1].x-p[0].x)*(p[3].y-p[0].y)-
                          double(p[1].y-p[0].y)*(p[3].x-p[0].x);
        assert(std::abs(area)>0);
    }
    assert(code(-1)==0 && code(2)==lastCode);
    assert(code(std::numeric_limits<float>::quiet_NaN())==0);
    std::cout<<"PASS: 262144 endpoint pairs, exact transport, closed bounded four-pixel ribbons, max display "
             <<maximum<<" bytes\n";
}

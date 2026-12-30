#include "../mpc/Virion/src/SoftDestinationPicker.hpp"
#include <cstdlib>
#include <iostream>

namespace {
using Picker=VirionSoftDestinationPicker;
using virion_soft_destination_picker::destinationCount;

void check(bool condition,const char* message) {
    if(!condition) {
        std::cerr<<"FAIL: "<<message<<'\n';
        std::exit(1);
    }
}

unsigned code(unsigned token) {
    return (token-1)%destinationCount;
}

void type(Picker& picker,std::string_view text) {
    for(const unsigned char ch:text)picker.key(ch);
}

void testUnfilteredList() {
    Picker picker;
    picker.open(0,0);
    check(picker.normalScroll()==1 && picker.rows()[0]==destinationCount+1,
          "Off heads the list and marks the applied default");

    std::array<bool,destinationCount> seen{};
    std::string_view previous;
    const auto record=[&](unsigned token) {
        check(token>0 && token<=2*destinationCount,"each unfiltered row reports a valid TI destination");
        const auto choice=code(token);
        const std::string_view name=virion::virusSoftKnobDestinationLabel(choice);
        check(!seen[choice],"alphabetizing does not duplicate TI destinations");
        if(!previous.empty())check(!virion_soft_destination_picker::precedes(name,previous),
                                   "non-Off destinations are sorted without regard to case");
        seen[choice]=true;
        if(choice)previous=name;
    };

    constexpr auto lastTop=destinationCount-Picker::rowCount;
    for(size_t top=0;top<lastTop;++top) {
        picker.scroll(1.f-float(top)/float(lastTop));
        record(picker.rows()[0]);
    }
    picker.scroll(0);
    for(const auto row:picker.rows())record(row);
    check(picker.normalScroll()==0,"scrollbar bottom displays the last full viewport");
    check(std::all_of(seen.begin(),seen.end(),[](bool seenCode){return seenCode;}),
          "all 128 original destinations remain selectable");

    constexpr unsigned unisonLfoPhase=21;
    picker.open(2,unisonLfoPhase);
    const auto rows=picker.rows();
    const auto applied=std::find(rows.begin(),rows.end(),unisonLfoPhase+1+destinationCount);
    check(applied!=rows.end() && picker.normalScroll()<1,
          "opening reveals the applied destination and scrolls just far enough");
    const auto selection=picker.key(16+unsigned(applied-rows.begin()));
    check(selection && selection->slot==2 && selection->code==unisonLfoPhase && picker.mode()==Picker::closed,
          "a row returns the selected original code and closes the list");
}

void testSearchAndClose() {
    Picker picker;
    picker.open(1,63);
    picker.key(4);
    type(picker,"BeNd uP");
    check(picker.mode()==Picker::search && picker.query()=="BeNd uP",
          "the query retains the typed display text");
    check(picker.rows()[0]==63 && picker.rows()[1]==0 && picker.normalScroll()==1,
          "a case-insensitive substring finds Bend Up without inventing a second row");
    check(!picker.key(16) && picker.mode()==Picker::search,
          "row actions are inert while searching");
    picker.key(13);
    check(!picker.key(17) && picker.mode()==Picker::list,
          "Done retains the search and empty rows cannot apply");
    const auto bendUp=picker.key(16);
    check(bendUp && bendUp->slot==1 && bendUp->code==62,
          "the filtered row still returns Bend Up's original TI code");

    picker.open(0,62);
    picker.key(4);
    type(picker,"zzz");
    check(picker.rows()[0]==0,"an unmatched query hides every row");
    picker.key(8);
    check(picker.query()=="zz","Backspace removes the last key");
    picker.key(127);
    check(picker.query().empty() && picker.rows()[0]==1,"Clear restores the full list from the top");
    for(unsigned i=0;i<100;++i)picker.key('a');
    check(picker.query().size()==Picker::maxQuery,"the query fits the fixed MPC text display");
    picker.key(27);
    check(picker.mode()==Picker::closed && picker.query().empty() && !picker.key(16),
          "cancel discards search state and leaves stale row actions inert");

    picker.open(0,0);
    picker.key(7);
    check(picker.normalScroll()<1,"Next pages through the available choices");
    picker.key(6);
    check(picker.normalScroll()==1 && picker.rows()[0]==destinationCount+1,
          "Previous returns to the start and preserves the original highlight");
}
}

int main() {
    testUnfilteredList();
    testSearchAndClose();
    std::cout<<"PASS: searchable Soft Knob destination catalogue, scrolling and stable TI choices\n";
}

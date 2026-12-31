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
    check(picker.count()==destinationCount && picker.cursor()==0 && picker.normalScroll()==1 &&
          picker.rows()[0]==destinationCount+1,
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
    const size_t row=size_t(applied-rows.begin());
    picker.selectRow(row);
    picker.selectRow(row);
    check(picker.mode()==Picker::list,"repeated single taps stage the row without confirming");
    const auto selection=picker.confirm();
    check(selection && selection->slot==2 && selection->code==unisonLfoPhase && picker.mode()==Picker::closed,
          "confirm returns the selected original code and closes the list");
    check(!picker.count() && picker.cursor()==-1 && !picker.confirm(),"closing clears the cursor and pending choice");
}

void testSearchAndClose() {
    Picker picker;
    picker.open(1,63);
    picker.key(4);
    type(picker,"BeNd uP");
    check(picker.mode()==Picker::search && picker.query()=="BeNd uP",
          "the query retains the typed display text");
    check(picker.count()==1 && picker.cursor()==0 && picker.rows()[0]==destinationCount+63 &&
          picker.rows()[1]==0 && picker.normalScroll()==1,
          "a case-insensitive substring finds and highlights Bend Up without inventing a second row");
    picker.selectRow(0);
    check(!picker.confirm() && picker.mode()==Picker::search,
          "row actions and Select are inert while searching");
    picker.key(13);
    picker.selectRow(1);
    check(picker.mode()==Picker::list && picker.cursor()==0,
          "Done retains the search and empty rows cannot apply");
    picker.selectRow(0);
    const auto bendUp=picker.confirm();
    check(bendUp && bendUp->slot==1 && bendUp->code==62,
          "the filtered row still returns Bend Up's original TI code");

    picker.open(0,62);
    picker.key(4);
    type(picker,"zzz");
    check(!picker.count() && picker.cursor()==-1 && picker.rows()[0]==0,"an unmatched query hides every row");
    picker.key(8);
    check(picker.query()=="zz","Backspace removes the last key");
    picker.key(127);
    check(picker.query().empty() && picker.count()==destinationCount && picker.rows()[0]==destinationCount+1,
          "Clear restores the full list from the top and highlights Off");
    for(unsigned i=0;i<100;++i)picker.key('a');
    check(picker.query().size()==Picker::maxQuery,"the query fits the fixed MPC text display");
    picker.key(27);
    picker.selectRow(0);
    check(picker.mode()==Picker::closed && picker.query().empty() && !picker.confirm(),
          "cancel discards search state and leaves stale row actions inert");
}

void testNavigation() {
    Picker picker;
    picker.open(0,0);
    picker.key(7);
    check(picker.normalScroll()<1 && picker.cursor()==int(Picker::rowCount) && picker.rows().front()>destinationCount,
          "Next pages through the available choices and moves focus to a visible row");
    picker.key(6);
    check(picker.normalScroll()==1 && picker.cursor()==int(Picker::rowCount-1) && picker.rows().back()>destinationCount,
          "Previous returns to the start and clamps focus to the nearest visible row");
    picker.move(int(destinationCount-1));
    const auto last=picker.rows().back();
    check(last>destinationCount && picker.normalScroll()==0,"wheel focus reveals the last destination");
    check(Picker::sameRow(last,last-destinationCount) && !Picker::sameRow(last,picker.rows().front()) &&
          !Picker::sameRow(0,0),"a highlight update preserves row identity but a replaced or empty row does not");
    const auto chosen=picker.confirm();
    check(chosen && chosen->code==code(last),"the wheel confirms the currently focused original code");
}
}

int main() {
    testUnfilteredList();
    testSearchAndClose();
    testNavigation();
    std::cout<<"PASS: searchable Soft Knob destinations, staged and confirmed choices, wheel and scrolling\n";
}

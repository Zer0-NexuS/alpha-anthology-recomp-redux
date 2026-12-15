#include "recomp_hostkit/menu.hpp"
#include <iostream>
#include <stdexcept>
using namespace rhk::ui;
struct Capture final:Painter{
    struct Text{std::string value;float x,y;};std::vector<Text> labels;
    Size extent()const override{return {1920,1080};}
    float text_width(std::string_view s,bool small)const override{return s.size()*(small?10.f:16.f);}
    void rect(float,float,float,float,Color)override{}
    void gradient(float,float,float,float,unsigned)override{}
    void text(std::string_view s,float x,float y,Color,bool)override{if(s.starts_with("ROW "))labels.push_back({std::string(s),x,y});}
    std::optional<Size> brand_size()const override{return {};}
    void brand(float,float,float,float,unsigned)override{}
};
int main()try{
    unsigned checks=0;
    for(unsigned layout=0;layout<3;++layout)for(unsigned count:{1,7,17,128}){
        Page p;p.title="ALPHA 3";p.root=layout==0;p.cards=layout==2;
        for(unsigned n=0;n<count;++n){Row r;r.id=std::to_string(n);r.label="ROW "+std::to_string(n);p.rows.push_back(r);}
        Menu menu([&](auto){return p;});menu.open(true);
        for(unsigned n=0;n<count;++n){
            Capture c;menu.draw(c);bool selectedVisible=false;
            for(auto &text:c.labels){
                if(text.y<0||text.y+48>936)throw std::runtime_error("Menu text overlaps reserved status/footer area");
                const int row=std::stoi(text.value.substr(4));if(menu.hit(text.x+4,text.y+8)!=row)throw std::runtime_error("Visible menu label and mouse target differ");
                selectedVisible|=row==int(n);
            }
            if(!selectedVisible||menu.selection()!=int(n))throw std::runtime_error("Keyboard-selected row is not visible");
            if(menu.hit(28,1000)!=-1)throw std::runtime_error("Footer contains an active menu row");
            menu.key(Key::Down);++checks;
        }
        if(menu.selection()!=0)throw std::runtime_error("Menu did not wrap after last choice");
    }
    std::cout<<"Menu layout: "<<checks<<"/459 selected rows visible, above footer, keyboard reachable and mouse-aligned across narrow/list/card pages.\n";return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<"\n";return 2;}

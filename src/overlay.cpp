#include "overlay.hpp"
#include "font.hpp"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace al {
namespace {
std::array<unsigned,7> glyph(char c) {
    switch (c) {
    case 'A': return {14,17,17,31,17,17,17}; case 'B': return {30,17,17,30,17,17,30};
    case 'C': return {14,17,16,16,16,17,14}; case 'D': return {30,17,17,17,17,17,30};
    case 'E': return {31,16,16,30,16,16,31}; case 'F': return {31,16,16,30,16,16,16};
    case 'G': return {14,17,16,23,17,17,15}; case 'H': return {17,17,17,31,17,17,17};
    case 'I': return {14,4,4,4,4,4,14}; case 'J': return {7,2,2,2,18,18,12};
    case 'K': return {17,18,20,24,20,18,17}; case 'L': return {16,16,16,16,16,16,31};
    case 'M': return {17,27,21,21,17,17,17}; case 'N': return {17,25,25,21,19,19,17};
    case 'O': return {14,17,17,17,17,17,14}; case 'P': return {30,17,17,30,16,16,16};
    case 'Q': return {14,17,17,17,21,18,13}; case 'R': return {30,17,17,30,20,18,17};
    case 'S': return {15,16,16,14,1,1,30}; case 'T': return {31,4,4,4,4,4,4};
    case 'U': return {17,17,17,17,17,17,14}; case 'V': return {17,17,17,17,17,10,4};
    case 'W': return {17,17,17,21,21,21,10}; case 'X': return {17,17,10,4,10,17,17};
    case 'Y': return {17,17,10,4,4,4,4}; case 'Z': return {31,1,2,4,8,16,31};
    case '0': return {14,17,19,21,25,17,14}; case '1': return {4,12,4,4,4,4,14};
    case '2': return {14,17,1,2,4,8,31}; case '3': return {30,1,1,14,1,1,30};
    case '4': return {2,6,10,18,31,2,2}; case '5': return {31,16,16,30,1,1,30};
    case '6': return {14,16,16,30,17,17,14}; case '7': return {31,1,2,4,8,8,8};
    case '8': return {14,17,17,14,17,17,14}; case '9': return {14,17,17,15,1,1,14};
    case '.': return {0,0,0,0,0,6,6}; case ':': return {0,6,6,0,6,6,0};
    case ',': return {0,0,0,0,6,6,4}; case ';': return {0,6,6,0,6,6,4};
    case '-': return {0,0,0,31,0,0,0}; case '+': return {0,4,4,31,4,4,0};
    case '/': return {1,2,2,4,8,8,16}; case '[': return {14,8,8,8,8,8,14};
    case ']': return {14,2,2,2,2,2,14}; case '>': return {16,8,4,2,4,8,16};
    case '<': return {1,2,4,8,4,2,1}; case '%': return {25,25,2,4,8,19,19};
    default: return {};
    }
}
bool contains(Rect r, float x, float y) { return x >= r.x && y >= r.y && x < r.x+r.w && y < r.y+r.h; }
struct EnvironmentInfo { std::string_view model, watch, limits; };
EnvironmentInfo environmentInfo(Preset preset) {
    switch (preset) {
    case Preset::Membranes: return {
        "FOUR PARTICLE TYPES ATTRACT OR REPEL EACH OTHER WITH DIFFERENT LOCAL RULES. VERY CLOSE PARTICLES PUSH APART.",
        "WATCH MIXED CLUSTERS FORM, MERGE AND REARRANGE. COLOUR IDENTIFIES PARTICLE TYPE.",
        "BODIES REMAIN PERMEABLE. PARTICLE COUNT IS FIXED. FOOD, GROWTH AND REPRODUCTION ARE NOT MODELLED."};
    case Preset::Pursuit: return {
        "A TYPE CAN PULL TOWARD ANOTHER THAT PUSHES IT AWAY. THESE CYCLIC, ASYMMETRIC INTERACTIONS DRIVE COLLECTIVE MOTION.",
        "LOOK FOR CHASING PAIRS, TURNING GROUPS AND MOVING CLUSTERS. ZOOM IN TO FOLLOW INDIVIDUAL TYPES.",
        "MOTION IS DRIVEN BY THE INTERACTION RULES. THERE IS NO FOOD BUDGET, INHERITANCE OR REPRODUCTION."};
    case Preset::Symbiosis: return {
        "SELECTED TYPE PAIRS ATTRACT WHILE OTHER PAIRS REPEL. STRONGER DAMPING SLOWS MOTION AS COMPATIBLE GROUPS ASSEMBLE.",
        "LOOK FOR MIXED GROUPS AND THE WAY DIFFERENT TYPES SORT INTO DISTINCT NEIGHBOURHOODS.",
        "SYMBIOSIS DESCRIBES THE PATTERN. RESOURCE EXCHANGE, GROWTH AND INHERITANCE ARE FUTURE WORK."};
    case Preset::Protocells: return {
        "MATERIAL PATCHES EXCHANGE ACTIVATION AND RECOVERY SIGNALS. ENERGY FUNDS CONTRACTION AND MOTION; FOOD CAN STEER LOCAL DIRECTIONS.",
        "FOLLOW A BODY FOR 30-60 SIM SECONDS. STOP FEEDING WITH G, THEN RESTORE IT TO OBSERVE DEPLETION AND RECOVERY.",
        "BODIES REMAIN PERMEABLE. WOUNDS REMOVE MATERIAL. GROWTH, REPAIR BY NEW MATERIAL AND REPRODUCTION ARE FUTURE WORK."};
    case Preset::Filaments: return {
        "ALIGNING PATCH DIRECTIONS BIAS FORCES INTO LONG BODIES. ACTIVATION, SLOW RECOVERY AND ENERGY-FUNDED CONTRACTION DRIVE CHANGE.",
        "LOOK FOR ELONGATION, BENDING AND CHANGING REGULATION. FOOD DEPLETION CAN SLOW ACTIVE CHANGES.",
        "MATERIAL CAN REARRANGE OR BE REMOVED BY WOUNDING. GROWTH, HEREDITY AND REPRODUCTION ARE FUTURE WORK."};
    case Preset::Tissue: return {
        "CONNECTED CELLS GROW AND BUD. U ENABLES NEURAL CONTROL; O ENABLES FUNDED GERMLINE BUDS. LOCAL SIGNALS REGULATE TISSUE WITHOUT A SHARED MOTOR PULSE.",
        "FOLLOW BRANCHES AND NEW BUDS. B TOGGLES ELASTIC FORCES. D WOUNDS TISSUE; R RESEEDS. HOVER SHOWS DEVELOPMENTAL ANCESTRY AND NEURAL STATE.",
        "FOUNDERS AND THE GERMLINE RULE ARE CONSTRUCTED. BUDS DEVELOP LOCALLY; SHAPE COPYING, EVOLVED DEVELOPMENT AND OPEN-ENDED EVOLUTION ARE NOT ESTABLISHED."};
    case Preset::Ecosystem: return {
        "PLANTS GROW SLOWLY AND SPREAD. PATCHES GRAZE, GROW AND DIVIDE. FOUNDER FAMILIES CHASE OR EVADE EACH OTHER WHILE RELATED MATERIAL COHERES.",
        "LOOK FOR TURNING GROUPS, CHASES AND GRAZED CLEARINGS. C TOGGLES CHASING; Q MAPS PLANTS; P HIDES THEIR BACKDROP. HOVER FOR INTAKE AND GROWTH.",
        "BODIES ARE PERMEABLE CONNECTED MATERIAL. DIVISION IS LOCAL. LIVING PREY ARE NOT DIGESTED. G STOPS MINERAL INPUT; PLANTS CAN USE REMAINING SOIL."};
    }
    return {};
}
}

const std::array<std::uint8_t,FontWidth*FontHeight>& fontAtlas() {
    static const auto pixels=[] {
        std::array<std::uint8_t,FontWidth*FontHeight> result{};
        for (unsigned c=0;c<128;++c) {
            const auto rows=glyph(static_cast<char>(c));
            for (unsigned y=0;y<7;++y) for (unsigned x=0;x<5;++x)
                if ((rows[y]>>(4-x))&1u) result[(c/16*8+y)*FontWidth+c%16*8+x]=255;
        }
        result.back()=255; // Solid texel for panels/lines drawn through this pipeline.
        return result;
    }();
    return pixels;
}

Rect Overlay::canvas(int width, int height) { return {272,72,static_cast<float>(width)-272,static_cast<float>(height)-112}; }

void Overlay::rect(Rect r, Color color) {
    const float u=(FontWidth-.5f)/FontWidth,v=(FontHeight-.5f)/FontHeight;
    quad(r,color,u,v,u,v);
}

void Overlay::quad(Rect r, Color color, float u0,float v0,float u1,float v1) {
    const float x0 = r.x / width_ * 2 - 1, x1 = (r.x+r.w) / width_ * 2 - 1;
    const float y0 = 1 - r.y / height_ * 2, y1 = 1 - (r.y+r.h) / height_ * 2;
    const auto vertex=[&](float x,float y,float u,float v) { vertices_.push_back({x,y,u,v,color.r,color.g,color.b,color.a}); };
    vertex(x0,y0,u0,v0); vertex(x1,y0,u1,v0); vertex(x1,y1,u1,v1);
    vertex(x0,y0,u0,v0); vertex(x1,y1,u1,v1); vertex(x0,y1,u0,v1);
}

void Overlay::text(float x, float y, std::string_view label, Color color, float scale) {
    if (scale==1.0f) { x=std::floor(x); y=std::floor(y); }
    for (char c : label) {
        const unsigned code=static_cast<unsigned char>(c);
        if (code<128 && c!=' ') {
            const float u0=(code%16*8.0f)/FontWidth,v0=(code/16*8.0f)/FontHeight;
            quad({x,y,5*scale,7*scale},color,u0,v0,u0+5.0f/FontWidth,v0+7.0f/FontHeight);
        }
        x += scale * 6;
    }
}

void Overlay::button(Rect r, std::string_view label, Action action, bool active, float scale) {
    const bool hover = contains(r,mouseX_,mouseY_);
    rect(r, active ? Color{.11f,.26f,.25f} : hover ? Color{.13f,.17f,.21f} : Color{.075f,.095f,.12f});
    if (active) rect({r.x,r.y,2,r.h},{.25f,.88f,.72f});
    text(r.x+(scale<1.5f ? 9 : 12),r.y+(r.h-7*scale)/2,label,active ? Color{.48f,.98f,.82f} : Color{.70f,.76f,.80f},scale);
    buttons_.push_back({r,action});
}
void Overlay::checkbox(Rect r,std::string_view label,Action action,bool checked) {
    if (contains(r,mouseX_,mouseY_)) rect(r,{.075f,.095f,.12f});
    const float x=r.x+2,y=r.y+(r.h-16)/2;
    rect({x,y,16,16},{.24f,.35f,.38f});
    rect({x+1,y+1,14,14},checked ? Color{.10f,.32f,.27f} : Color{.045f,.060f,.078f});
    if (checked) {
        for (int i=0;i<3;++i) rect({x+3+i*2.0f,y+7+i*2.0f,2,2},{.48f,.98f,.82f});
        for (int i=0;i<5;++i) rect({x+7+i*1.0f,y+11-i*2.0f,2,2},{.48f,.98f,.82f});
    }
    text(r.x+27,r.y+(r.h-7.7f)/2,label,{.80f,.86f,.89f},1.1f);
    buttons_.push_back({r,action});
}

float Overlay::wrappedText(float x,float y,float width,std::string_view label,Color color,float scale) {
    const auto columns=static_cast<std::size_t>(std::max(1.0f,std::floor(width/(6*scale))));
    while (!label.empty()) {
        auto end=std::min(columns,label.size());
        if (end<label.size() && label[end]!=' ') {
            const auto space=label.rfind(' ',end);
            if (space!=std::string_view::npos && space>0) end=space;
        }
        text(x,y,label.substr(0,end),color,scale);
        y+=scale*13;
        label.remove_prefix(end);
        while (!label.empty() && label.front()==' ') label.remove_prefix(1);
    }
    return y;
}

void Overlay::information(const UiState& s) {
    constexpr Color dim{.45f,.55f,.61f},light{.80f,.86f,.89f},mint{.28f,.91f,.73f};
    const Rect panel{296,137,static_cast<float>(width_)-320,static_cast<float>(height_)-201};
    rect(panel,{.045f,.064f,.080f});
    rect({panel.x,panel.y,panel.w,2},{.20f,.57f,.49f});
    const float left=panel.x+20,top=panel.y+22;
    text(left,top,std::string(presetName(s.preset))+" / FIELD GUIDE",light,2);
    text(left,top+27,"1024 X 640 / WRAPPING WORLD / 120 TICKS PER SIM SECOND",dim,1.05f);
    rect({left,top+48,panel.w-40,1},{.14f,.22f,.25f});
    const float scale=width_<1180 ? 1.0f : 1.25f;
    const float inner=panel.w-40,gap=28,column=(inner-gap)*.52f;
    const float right=left+column+gap;
    const auto info=environmentInfo(s.preset);
    float y=top+66;
    const auto section=[&](std::string_view title,std::string_view body) {
        text(left,y,title,mint,scale); y+=20;
        y=wrappedText(left,y,column,body,light,scale)+14;
    };
    section("HOW IT WORKS",info.model);
    section("WHAT TO OBSERVE",info.watch);
    text(left,y,"CURRENT SETTINGS",mint,scale); y+=20;
    char buffer[160];
    std::snprintf(buffer,sizeof(buffer),"RADIUS %.0f / STRENGTH %.0f / DAMPING %.1f",s.parameters.radius,s.parameters.strength,s.parameters.friction);
    y=wrappedText(left,y,column,buffer,light,scale);
    if (s.parameters.morphogenesis) {
        std::snprintf(buffer,sizeof(buffer),"SIGNALS %s / CONTRACTION %.2f / MOTILITY %.2f",s.parameters.signals ? "ON" : "OFF",s.parameters.contraction,s.parameters.motility);
        y=wrappedText(left,y,column,buffer,light,scale);
    }
    if (s.parameters.energyEnabled) std::snprintf(buffer,sizeof(buffer),s.parameters.vegetation ? "RESERVES ON / MINERAL INPUT %.2f" : "ENERGY ON / FOOD INPUT %.2f",s.parameters.feedRate);
    else std::snprintf(buffer,sizeof(buffer),"ENERGY BUDGET DISABLED");
    y=wrappedText(left,y,column,buffer,light,scale)+14;
    if (s.parameters.ecology) {
        std::snprintf(buffer,sizeof(buffer),"GROWTH %.3f / MUTATION %.0f%%",s.parameters.growthRate,100*s.parameters.mutationRate);
        y=wrappedText(left,y,column,buffer,light,scale)+8;
        std::snprintf(buffer,sizeof(buffer),"PLANT GROWTH %.2f / SPREAD %.2f",s.parameters.plantGrowth,s.parameters.plantSpread);
        y=wrappedText(left,y,column,buffer,light,scale);
        std::snprintf(buffer,sizeof(buffer),"ROLES %s / SHARE %.0f / CHASE %.1f",s.parameters.differentiation ? "ON" : "OFF",s.parameters.sharingRate,s.parameters.pursuit);
        if (s.parameters.structure) std::snprintf(buffer,sizeof(buffer),"NEURAL %s / %u PROGRAMS / 20 HZ",s.parameters.neural ? "ON" : "OFF",s.parameters.controllers ? static_cast<unsigned>(s.parameters.controllers->size()) : 0);
        y=wrappedText(left,y,column,buffer,light,scale)+8;
    }
    if (s.parameters.structure) {
        std::snprintf(buffer,sizeof(buffer),"BUDS %s / PERIOD %.0f S",s.parameters.propagules && s.parameters.budding ? "ON" : "OFF",s.parameters.budPeriod);
        y=wrappedText(left,y,column,buffer,light,scale)+8;
    }
    section("MODEL LIMITS",info.limits);

    y=top+66;
    text(right,y,"KEYBOARD AND MOUSE",mint,scale); y+=24;
    const auto shortcut=[&](std::string_view key,std::string_view description) {
        text(right,y,key,mint,scale);
        y=wrappedText(right+82,y,inner-column-gap-82,description,light,scale)+(width_<1180 ? 3 : 5);
    };
    shortcut("I","OPEN / CLOSE INFO");
    shortcut("SPACE","PAUSE / RESUME");
    shortcut("N","PAUSE AND STEP ONE TICK");
    shortcut("R","RESEED CURRENT WORLD");
    shortcut("1-7","CHANGE ENVIRONMENT");
    shortcut("V","CYCLE DISPLAY MODES");
    shortcut("T","BLACK / LIGHT SLIDE");
    shortcut("[ / ]","SLOWER / FASTER");
    shortcut("SCROLL","ZOOM AT CURSOR");
    shortcut("DRAG","LEFT / MIDDLE: PAN");
    shortcut("F","RESET CAMERA");
    shortcut("HOVER","PATCH AND BODY STATS");
    shortcut("H","TOGGLE MOUSEOVER INFO");
    if (s.parameters.morphogenesis) shortcut("D","WOUND AT CURSOR");
    if (s.parameters.energyEnabled) shortcut("G",s.parameters.vegetation ? "MINERAL INPUT ON / OFF" : "TOGGLE FOOD SUPPLY");
    if (s.parameters.ecology) shortcut("Q","NUTRIENT MAP");
    if (s.parameters.ecology) shortcut("L","FEED / MOVE / SUPPORT MAP");
    if (s.parameters.ecology) shortcut("C","TOGGLE CHASING");
    if (s.parameters.structure) {
        shortcut("B / U","STRUCTURE / NEURAL");
        shortcut("O","TOGGLE BUDDING");
    }
    if (s.parameters.vegetation) shortcut("P","PLANT BACKDROP");
    shortcut("S","SAVE IMAGE");
    shortcut("ESC","QUIT");
}

std::optional<Action> Overlay::hit(float x, float y) const {
    for (const auto& b : buttons_) if (contains(b.rect,x,y)) return b.action;
    return {};
}

void Overlay::build(int width, int height, const UiState& s, float mouseX, float mouseY) {
    width_=width; height_=height; mouseX_=mouseX; mouseY_=mouseY;
    vertices_.clear(); buttons_.clear();
    constexpr Color dim{.36f,.44f,.50f}, light{.80f,.86f,.89f}, mint{.28f,.91f,.73f};
    const bool lightSlide=s.mode==0 && !s.darkMode;
    const std::array<Color,4> colors{{mint,{.95f,.60f,.27f},{.42f,.57f,1},{.91f,.36f,.57f}}};
    rect({0,0,static_cast<float>(width),72},{.045f,.060f,.078f});
    rect({0,72,272,static_cast<float>(height)-72},{.042f,.055f,.071f});
    rect({271,72,1,static_cast<float>(height)-72},{.12f,.16f,.18f});
    rect({0,71,static_cast<float>(width),1},{.12f,.16f,.18f});
    if (s.infoOpen) rect(canvas(width,height),{.025f,.036f,.047f});
    for (int i=0;i<4;++i) rect({24.0f+(i%2)*9,24.0f+(i/2)*9,6,6},colors[i]);
    text(58,23,"ARTIFICIAL LIFE",light,2.0f);
    text(59,46,"A LABORATORY FOR EMERGENCE",dim,1.0f);
    text(303,31,"EXPERIMENT 001 / "+std::string(presetName(s.preset)),light);
    rect({static_cast<float>(width)-164,26,6,6},s.paused ? dim : mint);
    text(static_cast<float>(width)-148,25,s.paused ? "PAUSED" : "RUNNING",light);
    text(24,100,"WORLD",dim,1.2f);
    text(24,126,s.parameters.structure ? "STRUCTURAL TISSUE" : s.parameters.ecology ? "LIVING ECOSYSTEM" : s.parameters.active ? "ACTIVE TISSUE" : s.parameters.morphogenesis ? "MORPHOGENESIS" : "PARTICLE STUDY",light,2);
    text(24,152,s.parameters.structure ? "GROW / FORAGE / INHERIT" : s.parameters.active ? "PULSE / CONTRACT / FORAGE" : s.parameters.morphogenesis ? "SIGNALS / MATERIAL / SHAPE" : "LOCAL INTERACTIONS / 2D",dim,1.1f);
    button({24,186,108,34},s.paused ? "RESUME" : "PAUSE",Action::Pause);
    button({140,186,108,34},"STEP >",Action::Step);
    button({24,228,224,32},"RESEED WORLD  [R]",Action::Reset);
    checkbox({24,270,224,24},"MOUSEOVER INFO  [H]",Action::Inspection,s.inspectionEnabled);
    text(24,306,"ENVIRONMENT",dim,1.2f);
    button({24,326,224,30},"1  MEMBRANES",Action::Membranes,s.preset==Preset::Membranes);
    button({24,360,224,30},"2  PURSUIT",Action::Pursuit,s.preset==Preset::Pursuit);
    button({24,394,224,30},"3  SYMBIOSIS",Action::Symbiosis,s.preset==Preset::Symbiosis);
    button({24,428,224,30},"4  PROTOCELLS",Action::Protocells,s.preset==Preset::Protocells);
    button({24,462,224,30},"5  FILAMENTS",Action::Filaments,s.preset==Preset::Filaments);
    button({24,496,224,30},"6  ECOSYSTEM",Action::Ecosystem,s.preset==Preset::Ecosystem);
    button({24,530,224,30},"7  TISSUE",Action::Tissue,s.preset==Preset::Tissue);
    if (s.parameters.ecology && height>=836) {
        text(24,580,"POPULATION / LINEAGES",dim,1.2f);
        unsigned total=0; for (const auto count : s.ecology.lineages) total+=count;
        for (int i=0;i<4;++i) {
            const float y=604.0f+i*20;
            rect({24,y,6,6},colors[i]);
            char row[80]; std::snprintf(row,sizeof(row),"%u",s.ecology.lineages[i]);
            text(40,y-1,row,light,1.1f);
            rect({99,y,149*(total ? static_cast<float>(s.ecology.lineages[i])/total : 0),6},colors[i]);
        }
        char row[96];
        std::snprintf(row,sizeof(row),"BIRTHS %u / DEATHS %u",s.ecology.births,s.ecology.deaths); text(24,690,row,light,1.0f);
        std::snprintf(row,sizeof(row),"MUTATIONS %u / BUDS %u",s.ecology.mutations,s.ecology.propagules); text(24,711,row,light,1.0f);
        text(24,732,"Q: FOOD / REMAINS MAP",dim,1.0f);
        button({24,754,224,30},s.parameters.feedRate>0 ? "G  MINERALS ON" : "G  MINERALS OFF",Action::Feeding,s.parameters.feedRate>0);
    } else if (!s.parameters.ecology && s.parameters.morphogenesis && height>=772) {
        // The sixth environment occupies the former legend heading.
        text(24,580,"REGULATION VIEW [V]",dim,1.2f);
        rect({24,604,6,6},{1,.64f,.20f}); text(40,602,"AMBER: ACTIVATOR",light,1.1f);
        rect({24,626,6,6},{.18f,.88f,.72f}); text(40,624,"TEAL: BOUNDARY",light,1.1f);
        rect({24,648,6,6},{.57f,.40f,.96f}); text(40,646,"VIOLET: INHIBITOR",light,1.1f);
        text(24,660,"D: WOUND AT CURSOR",dim,1.1f);
        text(24,684,s.parameters.signals ? (s.parameters.active ? "ACTIVATION / RECOVERY ON" : "LOCAL SIGNALLING ON") : "LOCAL SIGNALLING OFF",dim,1.05f);
        text(24,706,"FIXED MASS / NO GROWTH",dim,1.05f);
        if (height>=842 && s.parameters.energyEnabled) button({24,740,224,30},s.parameters.feedRate>0 ? "G  FEEDING ON" : "G  FEEDING OFF",Action::Feeding,s.parameters.feedRate>0);
        else if (height>=842) text(24,752,"ENERGY DISABLED / CONTROL",dim,1.05f);
    } else if (!s.parameters.morphogenesis && height >= 832) {
        text(24,580,"INTERACTION MATRIX",dim,1.2f);
        for (int y=0;y<4;++y) {
            rect({24,585.0f+y*21,5,13},colors[y]);
            for (int x=0;x<4;++x) {
                float a=s.parameters.attraction[y*4+x];
                Color c = a > 0 ? Color{.10f,.25f+.45f*a,.23f+.3f*a} : Color{.23f-.4f*a,.11f,.17f-.2f*a};
                rect({40.0f+x*48,585.0f+y*21,41,16},c);
            }
        }
        text(24,684,"SPECIES",dim,1.2f);
        for (int i=0;i<4;++i) {
            rect({24.0f+i*57,707,6,6},colors[i]);
            text(37.0f+i*57,706,std::to_string(i+1),light,1.1f);
        }
        text(24,741,"ORGANISATION BASELINE",dim,1.05f);
    }
    if (height>=886) button({24,800,224,30},s.darkMode ? "T  BLACK BACKGROUND" : "T  LIGHT SLIDE",Action::Theme,s.darkMode);
    rect({0,static_cast<float>(height)-40,static_cast<float>(width),40},{.045f,.060f,.078f});
    rect({0,static_cast<float>(height)-40,static_cast<float>(width),1},{.12f,.16f,.18f});
    char buffer[192];
    if (s.parameters.ecology) std::snprintf(buffer,sizeof(buffer),"%u/%u PATCHES / S%u",s.count,s.capacity,s.seed);
    else std::snprintf(buffer,sizeof(buffer),"%u PARTICLES / SEED %u",s.count,s.seed);
    text(24,static_cast<float>(height)-24,buffer,dim,1.1f);
    std::snprintf(buffer,sizeof(buffer),"T %.2f S / %llu TICKS",s.tick*static_cast<double>(TickDt),static_cast<unsigned long long>(s.tick));
    text(310,static_cast<float>(height)-24,buffer,light,1.1f);
    if (width >= 1200) text(620,static_cast<float>(height)-24,"SCROLL ZOOM / DRAG PAN / F HOME",dim,1.0f);
    std::snprintf(buffer,sizeof(buffer),"%.0f FPS",s.fps);
    text(static_cast<float>(width)-92,static_cast<float>(height)-24,buffer,dim,1.1f);
    const float tabScale=width<1100 ? 1.0f : width<1250 ? 1.1f : 1.5f;
    const float padding=width<1250 ? 18.0f : 24.0f;
    float tabX=296;
    const auto tab=[&](std::string_view label,Action action,bool active) {
        const float w=label.size()*6*tabScale+padding;
        button({tabX,89,w,30},label,action,active,tabScale); tabX+=w+6;
    };
    tab("MICROSCOPE",Action::Microscope,!s.infoOpen && s.mode==0);
    tab("PARTICLES",Action::Particles,!s.infoOpen && s.mode==1);
    tab("DENSITY",Action::Density,!s.infoOpen && s.mode==2);
    tab("REGULATION",Action::Regulation,!s.infoOpen && s.mode==3);
    tab("ENERGY",Action::Energy,!s.infoOpen && s.mode==4);
    tab("NUTRIENTS",Action::Nutrients,!s.infoOpen && s.mode==5);
    tab("ROLES",Action::Roles,!s.infoOpen && s.mode==6);
    tab("INFO [I]",Action::Info,s.infoOpen);
    const std::string_view saveLabel=width<1100 ? "SAVE" : "SAVE IMAGE";
    const float saveWidth=saveLabel.size()*6*tabScale+padding;
    button({static_cast<float>(width)-24-saveWidth,89,saveWidth,30},saveLabel,Action::Capture,false,tabScale);
    if (s.infoOpen) { information(s); return; }
    if (s.parameters.structure) button({static_cast<float>(width)-630,static_cast<float>(height)-158,210,28},s.parameters.propagules && s.parameters.budding ? "O  BUDDING ON" : "O  BUDDING OFF",Action::Budding,s.parameters.propagules && s.parameters.budding,1.0f);
    std::snprintf(buffer,sizeof(buffer),"%.2fX",s.speed);
    button({296,static_cast<float>(height)-88,32,28},"-",Action::Slower);
    text(342,static_cast<float>(height)-79,buffer,lightSlide ? Color{.20f,.26f,.31f} : light,1.3f);
    button({414,static_cast<float>(height)-88,32,28},"+",Action::Faster);
    if (s.mode==3 || s.mode==5 || s.mode==6) {
        const float y=static_cast<float>(height)-78;
        const auto key=[&](float x,Color color,std::string_view label) {
            rect({x,y,6,6},color); text(x+12,y-1,label,light,1.0f);
        };
        if (s.mode==3) {
            key(476,{1,.64f,.20f},"ACTIVATOR");
            key(560,{.57f,.40f,.96f},"INHIBITOR");
            key(644,{.18f,.88f,.72f},"BOUNDARY");
        } else if (s.mode==5) {
            key(476,{.34f,.42f,.33f},s.parameters.vegetation ? "PLANTS" : "FOOD"); key(560,{.24f,.16f,.12f},"REMAINS"); key(650,{.12f,.20f,.24f},"MINERALS");
        } else {
            key(476,{.16f,.94f,.72f},"FEED"); key(548,{1,.62f,.20f},"MOVE"); key(620,{.59f,.41f,.98f},"SUPPORT");
            if (!s.parameters.differentiation) text(476,y-17,"FIXED ALLOCATION / CONTROL",dim,1.0f);
        }
    } else if (s.mode==4) {
        const float y=static_cast<float>(height)-76;
        text(476,y-15,"RESERVE 0",dim,1.0f); text(650,y-15,"1 FULL",dim,1.0f);
        for (unsigned i=0;i<100;++i) {
            const float e=i/99.0f,t=e<.5f ? e*2 : (e-.5f)*2;
            const Color a=e<.5f ? Color{.78f,.22f,.43f} : Color{1,.65f,.23f};
            const Color b=e<.5f ? Color{1,.65f,.23f} : Color{.20f,.92f,.74f};
            rect({476+i*2.2f,y,2.2f,4},{a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t});
        }
    }
    std::snprintf(buffer,sizeof(buffer),"ZOOM %.2fX",s.zoom);
    text(static_cast<float>(width)-152,static_cast<float>(height)-79,buffer,lightSlide ? Color{.20f,.26f,.31f} : dim,1.1f);
    // World-space scale bar computed from the current camera, in simulation units.
    const auto cv=cameraView(Camera{WorldWidth/2,WorldHeight/2,s.zoom},canvas(width,height));
    const float px=32.0f/cv.width*canvas(width,height).w;
    rect({static_cast<float>(width)-180,static_cast<float>(height)-115,px,2},dim);
    text(static_cast<float>(width)-180,static_cast<float>(height)-136,"32 UNITS",dim,1);
    if (s.parameters.vegetation && s.mode!=2)
        button({static_cast<float>(width)-300,static_cast<float>(height)-120,100,28},s.plantsVisible ? "P PLANTS ON" : "P PLANTS OFF",Action::Plants,s.plantsVisible,1.0f);
    if (s.parameters.ecology)
        button({static_cast<float>(width)-410,static_cast<float>(height)-120,100,28},s.parameters.pursuit>0 ? "C CHASING ON" : "C CHASING OFF",Action::Chasing,s.parameters.pursuit>0,1.0f);
    if (s.parameters.structure)
        button({static_cast<float>(width)-520,static_cast<float>(height)-120,100,28},s.parameters.bondStrength>0 ? "B MEMORY ON" : "B MEMORY OFF",Action::Structure,s.parameters.bondStrength>0,1.0f);
    if (s.parameters.structure)
        button({static_cast<float>(width)-630,static_cast<float>(height)-120,100,28},s.parameters.neural ? "U NEURAL ON" : "U NEURAL OFF",Action::Neural,s.parameters.neural,1.0f);
    if (s.inspectionEnabled && s.inspection) {
        const auto& hit=*s.inspection;
        const auto& p=hit.particle; const auto& b=hit.body;
        const bool brain=neuralActive(p,s.parameters);
        const float extra=(s.parameters.ecology ? 105.0f : 0)+(brain ? 21.0f : 0);
        const float cardWidth=294, cardHeight=378+extra;
        float x=mouseX_+20, y=mouseY_+20;
        if (x+cardWidth>width-12) x=mouseX_-cardWidth-20;
        x=std::clamp(x,284.0f,static_cast<float>(width)-cardWidth-12);
        const float bottom=static_cast<float>(height)-cardHeight-48;
        y=std::clamp(y,std::min(130.0f,bottom),bottom);
        rect({x-1,y-1,cardWidth+2,cardHeight+2},{.25f,.39f,.40f});
        rect({x,y,cardWidth,cardHeight},{.035f,.052f,.07f,.97f});
        std::snprintf(buffer,sizeof(buffer),s.parameters.ecology ? "PATCH %u / FAMILY %u" : "PATCH %u / SPECIES %u",p.id,p.species+1); text(x+16,y+18,buffer,mint,1.3f);
        if (s.parameters.ecology) std::snprintf(buffer,sizeof(buffer),"POS %.1f/%.1f / V %.2f",p.x,p.y,std::hypot(p.vx,p.vy));
        else std::snprintf(buffer,sizeof(buffer),"POSITION  %.1f / %.1f",p.x,p.y);
        text(x+16,y+46,buffer,light,1.1f);
        if (s.parameters.ecology) {
            const auto g=traits(p.genome);
            std::snprintf(buffer,sizeof(buffer),"SHAPE %.2f MOVE %.2f META %.2f ADH %.2f",g.elongation,g.motility,g.metabolism,g.adhesion);
        } else std::snprintf(buffer,sizeof(buffer),"SPEED     %.3f",std::hypot(p.vx,p.vy));
        text(x+16,y+67,buffer,light,s.parameters.ecology ? 1.0f : 1.1f);
        if (s.parameters.structure) std::snprintf(buffer,sizeof(buffer),"DENS %.1f / EDIBLE %.2f",p.density,std::max(0.0f,p.food*PlantCapacity-s.parameters.plantRefuge));
        else if (s.parameters.vegetation) std::snprintf(buffer,sizeof(buffer),"DENSITY %.2f / FOOD %.2f",p.density,p.food*PlantCapacity);
        else std::snprintf(buffer,sizeof(buffer),"DENSITY   %.3f",p.density);
        text(x+16,y+88,buffer,light,1.1f);
        if (s.parameters.energyEnabled) std::snprintf(buffer,sizeof(buffer),"ENERGY    %.3f / 1.000",p.energy);
        else std::snprintf(buffer,sizeof(buffer),"ENERGY OFF / CONTROL");
        text(x+16,y+109,buffer,light,1.1f);
        rect({x+16,y+128,262,4},{.14f,.19f,.22f}); rect({x+16,y+128,262*p.energy,4},mint);
        std::snprintf(buffer,sizeof(buffer),"WORK %.0f%% / TENSION %.3f",100*p.activity,p.tension); text(x+16,y+145,buffer,light,1.05f);
        if (s.parameters.structure) std::snprintf(buffer,sizeof(buffer),"LINKS %.0f / STRAIN %.3f",p.bondCount,p.bondStrain);
        else std::snprintf(buffer,sizeof(buffer),"A %.3f / I %.3f / M %.3f",p.activator,p.inhibitor,p.membrane);
        if (s.parameters.propagules) std::snprintf(buffer,sizeof(buffer),p.germline ? "LINKS %.0f / GERMLINE / WAIT %.0fS" : "LINKS %.0f / SOMATIC / AGE %.0fS",p.bondCount,p.germline ? std::max(0.0f,s.parameters.budPeriod-p.budClock) : p.organismAge);
        text(x+16,y+166,buffer,light,1.05f);
        if (s.parameters.ecology) {
            std::snprintf(buffer,sizeof(buffer),"BIOMASS %.3f / GENERATION %u",p.biomass,p.generation); text(x+16,y+187,buffer,light,1.0f);
            if (p.parentId==0xffffffffu) std::snprintf(buffer,sizeof(buffer),"FOUNDER FAMILY %u / SEED PATCH",p.species+1);
            else std::snprintf(buffer,sizeof(buffer),"FAMILY %u / PARENT %u",p.species+1,p.parentId);
            if (s.parameters.propagules) {
                if (p.organismParent==NoCell) std::snprintf(buffer,sizeof(buffer),"ORG %u / FOUNDER / GEN %u",p.organism,p.organismGeneration);
                else std::snprintf(buffer,sizeof(buffer),"ORG %u / FROM %u / GEN %u",p.organism,p.organismParent,p.organismGeneration);
            }
            text(x+16,y+208,buffer,light,1.0f);
            std::snprintf(buffer,sizeof(buffer),"INTAKE %.3f / GROWTH %.3f /S",p.intake,p.growth); text(x+16,y+229,buffer,mint,1.0f);
            std::snprintf(buffer,sizeof(buffer),"EFFORT F %.0f%% M %.0f%% S %.0f%%",100*p.feeding,100*p.movement,100*supportEffort(p)); text(x+16,y+250,buffer,light,1.05f);
            std::snprintf(buffer,sizeof(buffer),"FLOW %+.3f ENERGY/S",p.energyFlux); text(x+16,y+271,buffer,mint,1.05f);
        }
        if (brain) {
            float memory=0; for (float value:p.neuralMemory) memory+=value*value;
            std::snprintf(buffer,sizeof(buffer),"NET %u / STATE %.2f / COST %.3f",p.controller,std::sqrt(memory*.25f),p.neuralPaid);
            text(x+16,y+292,buffer,mint,1.0f);
        }
        y+=extra;
        rect({x+16,y+192,262,1},{.14f,.22f,.25f});
        std::snprintf(buffer,sizeof(buffer),"CONNECTED BODY %u",b.id); text(x+16,y+210,buffer,mint,1.2f);
        std::snprintf(buffer,sizeof(buffer),"PATCHES %u / BOUNDARY %u",b.patches,b.boundary); text(x+16,y+235,buffer,light,1.05f);
        if (s.parameters.ecology) std::snprintf(buffer,sizeof(buffer),"ENERGY %.2f / BIOMASS %.2f",b.totalEnergy,b.biomass);
        else std::snprintf(buffer,sizeof(buffer),"TOTAL ENERGY %.2f",b.totalEnergy);
        text(x+16,y+256,buffer,light,1.0f);
        std::snprintf(buffer,sizeof(buffer),"MEAN ENERGY %.3f / WORK %.0f%%",b.totalEnergy/b.patches,100*b.activity); text(x+16,y+277,buffer,light,1.0f);
        if (s.parameters.ecology) std::snprintf(buffer,sizeof(buffer),"RADIUS %.1f / SPEED %.2f",b.radius,b.speed);
        else std::snprintf(buffer,sizeof(buffer),"MEAN SPEED %.3f",b.speed);
        text(x+16,y+298,buffer,light,1.05f);
        if (s.parameters.ecology) std::snprintf(buffer,sizeof(buffer),"BODY F %.0f%% M %.0f%% S %.0f%%",100*b.feeding,100*b.movement,100*std::max(0.0f,1-b.feeding-b.movement));
        else std::snprintf(buffer,sizeof(buffer),"BODY A %.3f / I %.3f",b.activator,b.inhibitor);
        text(x+16,y+320,buffer,light,1.05f);
        if (s.parameters.ecology) {
            std::snprintf(buffer,sizeof(buffer),"INTAKE %.2f / GROWTH %.2f /S",b.intake,b.growth);
            text(x+16,y+338,buffer,mint,1.0f);
        }
        const auto age=s.tick>=hit.tick ? s.tick-hit.tick : 0;
        std::snprintf(buffer,sizeof(buffer),"SAMPLE AGE %.2f SIM S",age*static_cast<double>(TickDt)); text(x+16,y+354,buffer,dim,1.0f);
        // Reticle follows the selected sampled particle, including periodic images.
        const auto cv=cameraView(s.camera,canvas(width,height));
        const auto area=canvas(width,height);
        const float wx=cv.x+(mouseX_-area.x-area.w*.5f)/area.w*cv.width;
        const float wy=cv.y+(mouseY_-area.y-area.h*.5f)/area.h*cv.height;
        const float px=mouseX_+displacement(p.x-wx,WorldWidth)/cv.width*area.w;
        const float py=mouseY_+displacement(p.y-wy,WorldHeight)/cv.height*area.h;
        rect({px-8,py-1,5,2},mint); rect({px+3,py-1,5,2},mint);
        rect({px-1,py-8,2,5},mint); rect({px-1,py+3,2,5},mint);
    }
}
} // namespace al

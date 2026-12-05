#include "field_interaction.h"
#include "rts_save_test_utils.h"
#include <cassert>
#include <iostream>

using namespace aoe;
using namespace aoe::rts;
namespace f=field_ui;
namespace s=aoe::rts::save;

void routes(){
    constexpr int w=52,h=34;
    std::vector<std::uint8_t> grid(w*h);
    for(int layout=0;layout<16;++layout){
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)
            grid[y*w+x]=(x*13+y*7+layout*11)%19<3;
        const Cell start{6,8};
        grid[start.y*w+start.x]=0;
        std::vector<Cell> goals{{-1,0},{45,25},{47,27},{30,16},{51,33},{45,25},{52,34}};
        std::vector<Cell> expected;
        for(auto g:goals){
            auto p=findPath(w,h,grid,start,g);
            if(!p.empty()&&(expected.empty()||p.size()<expected.size()))expected=std::move(p);
        }
        auto actual=findPathToAny(w,h,grid,start,goals);
        assert(actual.size()==expected.size());
        if(!actual.empty()){
            assert(same(actual.front(),start)&&same(actual.back(),expected.back()));
            for(std::size_t i=0;i<actual.size();++i){
                assert(!grid[actual[i].y*w+actual[i].x]);
                if(i)assert(std::abs(actual[i].x-actual[i-1].x)+std::abs(actual[i].y-actual[i-1].y)==1);
            }
        }
        auto repeat=findPathToAny(w,h,grid,start,goals);
        assert(repeat.size()==actual.size());
        for(std::size_t i=0;i<actual.size();++i)assert(same(actual[i],repeat[i]));
    }
    std::fill(grid.begin(),grid.end(),0);
    auto tied=findPathToAny(w,h,grid,{10,10},{{10,12},{12,10}});
    assert(tied.size()==3&&same(tied.back(),{10,12}));
    grid[12*w+10]=1;
    auto next=findPathToAny(w,h,grid,{10,10},{{10,12},{12,10}});
    assert(next.size()==3&&same(next.back(),{12,10}));
    assert(findPathToAny(w,h,grid,{10,10},{{10,12},{-1,0}}).empty());
    assert(findPathToAny(w,h,grid,{10,10},{}).empty());
    assert(findPathToAny(w,h,{}, {10,10},{{12,10}}).empty());

    Match m;m.reset(Mission::TwinCrossings);const auto b=m.board();
    const Cell start{8,8},end{43,25};
    // Seal either passage and verify the other is sufficient; both sealed
    // must disconnect the board. No path can cross the liquid river tiles.
    for(int sealed=0;sealed<4;++sealed){
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)
            grid[y*w+x]=m.water({x,y})||
                (x==26&&((sealed&1&&y>=6&&y<=10)||(sealed&2&&y>=23&&y<=27)));
        auto route=findPathToAny(b.columns,b.rows,grid,start,{end,{44,25}});
        if(sealed==3){assert(route.empty());continue;}
        assert(!route.empty());
        for(auto c:route)assert(!m.water(c));
    }

    m.autoOpponent=false;
    const auto guard=m.units[6].id;
    assert(m.move(guard,{43,30})==Result::Ok);
    assert(same(m.unit(guard)->route.back(),{43,30}));
    // Actual simulation must complete this cross-river movement.
    for(int i=0;i<1800&&m.unit(guard)->order!=Order::Idle;++i)m.tick();
    assert(m.unit(guard)&&same(m.cell(*m.unit(guard)),{43,30}));
    const Id a=m.addUnit(0,UnitKind::Guard,{36,30}),d=m.addUnit(0,UnitKind::Ranger,{37,30});
    const auto formation=moveFormation(m,0,{a,d},{50,32},Formation::Line);
    assert(formation.result==Result::Ok);
    assert(m.unit(a)->goal.x>=48&&m.unit(d)->goal.x>=48);
    const Id crew=m.addUnit(0,UnitKind::Crew,{34,29});
    assert(m.construct(crew,BuildingKind::Habitat,{35,29})==Result::Ok);
    assert(m.buildingAt({35,29}));
    assert(m.move(crew,{52,33})==Result::Blocked);
}

void cameraAndSave(){
    Match m;m.reset(Mission::TwinCrossings);auto board=m.board();
    assert(board.cells()==1768);
    for(float zoom:{.75f,1.f,1.75f})for(int y=0;y<board.rows;++y)for(int x=0;x<board.columns;++x){
        auto cam=f::center({0,0,zoom,board},{float(x),float(y)});
        auto p=f::project(cam,float(x),float(y));
        assert(std::abs(p.x-f::origin.x)<.01f&&std::abs(p.y-f::origin.y)<.01f);
        assert(same(f::cellAt(cam,p),{x,y}));
        auto q=f::minimapPoint({float(x),float(y)},board);
        assert(same(f::minimapCell(q,board),{x,y}));
    }
    assert(same(f::minimapCell({-10,-10},board),{0,0}));
    assert(same(f::minimapCell({999,999},board),{51,33}));
    auto r=f::minimapRect(board);
    assert(std::abs(r.w*board.rows-r.h*board.columns)<board.rows);
    const auto id=m.addUnit(0,UnitKind::Crew,{51,33});
    auto cam=f::center({0,0,1.4f,board},{51,33});
    assert(f::boxUnits(m,cam,{470,230},{490,300})==std::vector<Id>{id});
    s::Snapshot original;original.match=m;original.cameraX=cam.x;original.cameraY=cam.y;original.zoom=cam.zoom;
    original.explored.assign(board.cells(),0);original.explored.back()=1;original.explored[52*30+43]=1;
    original.selection={id};original.match.autoOpponent=false;
    auto encoded=s::encode(original);s::Snapshot restored;
    assert(s::decode(encoded,restored)&&restored.explored==original.explored);
    assert(restored.selection==original.selection&&restored.cameraX==cam.x&&restored.cameraY==cam.y);
    assert(s::encode(restored)==encoded);
    auto v8=s::test::v10Fixture(original);v8[4]=8;s::test::repairChecksum(v8);
    assert(s::decode(v8,restored)&&s::encode(restored)==s::encode(s::test::migrated(original)));
    assert(s::decode(encoded,restored));
    s::Snapshot mismatched=original;mismatched.explored.resize(540);
    assert(s::encode(mismatched).empty());
    auto invalid=encoded;invalid[invalid.size()-5]=2;s::test::repairChecksum(invalid);
    assert(!s::decode(invalid,restored)&&s::encode(restored)==encoded);
    invalid=encoded;invalid.erase(invalid.end()-5);s::test::repairChecksum(invalid);
    assert(!s::decode(invalid,restored));
    invalid=s::test::v10Fixture(original);invalid[4]=7;s::test::repairChecksum(invalid);
    assert(!s::decode(invalid,restored));
    s::Snapshot legacy;legacy.match.reset(Mission::HoldRelay);legacy.explored.back()=1;
    auto old=s::test::v10Fixture(legacy);old[4]=7;s::test::repairChecksum(old);
    assert(s::decode(old,restored)&&restored.explored==legacy.explored);
    assert(s::encode(restored)==s::encode(s::test::migrated(legacy)));
}
int main(){
    routes();cameraAndSave();
    std::cout<<"Large battlefield: 1768 cells, both river crossings, route equivalence, far-edge construction, formations, camera, minimap and v7/v8 save validation passed\n";
}

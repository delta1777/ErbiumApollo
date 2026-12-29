#pragma once
// A way out of a pocket (a canyon, a fenced yard, a rooftop) for a bot that cannot get to the circle by steering alone.
// Bots steer by what is right in front of them, so in a pocket they paced up and down until the storm killed them
// (6 of 99 in a 13.40 match). This is A* over a grid laid from the bot's place; the caller says which steps can be
// walked or dropped (real collision traces), so nothing here moves a bot through anything.
#include <cmath>
#include <cstdint>
#include <queue>
#include <unordered_set>
#include <vector>
namespace BotRoute {
    struct Point { double X=0,Y=0,Z=0; bool Drop=false; }; // Drop: the step to this point needs a jump (over an edge or up a ledge)
    enum class Result { Working, Found, Closed };
    inline constexpr double Step=250., Gain=4000.; // grid size; a way is long enough when it ends this much nearer
    inline constexpr int MostNodes=2500;
    struct Search {
        struct Node { Point P; int I,J,Parent; double G,H; };
        struct Entry { double F; int N; bool operator<(const Entry& O)const{return F>O.F;} };
        std::vector<Node> Nodes; std::priority_queue<Entry> Open; std::unordered_set<uint64_t> Seen;
        double GoalX=0,GoalY=0,MaxDrop=0; int Best=0; double Grid=Step,GoalZ=0; bool Exact=false; /* Exact: to the very place (loot in a house), on a finer grid */ std::vector<Point> Way;
        static uint64_t Key(int I,int J,double Z){return (uint64_t(uint16_t(I))<<32)|(uint64_t(uint16_t(J))<<16)|uint16_t(int(std::floor(Z/200.)));}
        double Left(double X,double Y)const{return std::hypot(GoalX-X,GoalY-Y);}
        Search(Point From,double X,double Y,double Drop):GoalX(X),GoalY(Y),MaxDrop(Drop){
            Nodes.push_back({From,0,0,-1,0,Left(From.X,From.Y)});Open.push({Nodes[0].H,0});Seen.insert(Key(0,0,From.Z));
        }
        static constexpr double Fine=90.; static constexpr int MostFine=1600;
        void Precise(double Z){Exact=true;Grid=Fine;GoalZ=Z;}
        void Finish(int N){Way.clear();for(;N>0;N=Nodes[N].Parent)Way.insert(Way.begin(),Nodes[N].P);}
        // Looks at up to Count places. Walk(from, x, y, maxDrop, to&) -> can the bot get to the ground at x,y in one step.
        template<class F> Result Run(int Count,F&& Walk){
            const auto Start=Nodes[0].P;
            while(Count-->0){
                if(Open.empty() || int(Nodes.size())>=(Exact?MostFine:MostNodes)){
                    if(Exact)return Result::Closed;
                    if(Nodes[0].H-Nodes[Best].H<600)return Result::Closed;
                    Finish(Best);return Result::Found;
                }
                const int N=Open.top().N;Open.pop();const auto At=Nodes[N];
                if(At.H<Nodes[Best].H)Best=N;
                if(Exact){if(At.H<130 && std::fabs(At.P.Z-GoalZ)<200){Finish(N);return Result::Found;}}
                else if(At.H<200 || At.H<=Nodes[0].H-Gain){Finish(N);return Result::Found;}
                for(int DI=-1;DI<=1;++DI)for(int DJ=-1;DJ<=1;++DJ){
                    if(!DI && !DJ)continue;
                    const int I=At.I+DI,J=At.J+DJ;const double X=Start.X+I*Grid,Y=Start.Y+J*Grid;Point To;
                    if(!Walk(At.P,X,Y,MaxDrop,To) || !Seen.insert(Key(I,J,To.Z)).second)continue;
                    const double G=At.G+std::hypot(DI,DJ)*Grid+(To.Drop?300.:0.),H=Left(X,Y);
                    Nodes.push_back({To,I,J,N,G,H});Open.push({G+H*1.2+(Exact?std::fabs(To.Z-GoalZ)*.8:0.),int(Nodes.size())-1});
                }
            }
            return Result::Working;
        }
    };
    // Has the bot already failed at this step? A place it could not walk to is bad by itself; a ledge or edge it could not jump
    // is bad along its length, or the next ways lead to the same wall a metre farther on, again and again (13.40).
    inline bool Bad(const std::vector<Point>& Tried,double FromZ,const Point& To){
        for(auto& Q:Tried)if(std::fabs(Q.Z-FromZ)<400 && std::hypot(Q.X-To.X,Q.Y-To.Y)<(Q.Drop && To.Drop?700.:130.))return true;
        return false;
    }
    // Is the bot walking on the spot on its way to the circle? Call every tick while it is going there.
    struct Stall {
        double X=0,Y=0;float Time=0,Limit=8.f; // 20 m take 3.5 s at a run
        bool Update(double PX,double PY,float DT,bool Busy){
            if(std::hypot(PX-X,PY-Y)>2000.){X=PX;Y=PY;Time=0;}
            else if(!Busy)Time+=DT;
            return Time>=Limit;
        }
    };
    // Keeping the squad together must not turn into pacing on one spot for minutes (13.40: a quarter of all bots that went
    // round in circles were "regrouping"): the first of the squad waits a little and goes on, and somebody who gets no
    // nearer to the squad does something else for a while.
    struct Together {
        double Best=1.e12;float Wait=0,Still=0,Off=0;
        static constexpr float MostWait=8.f,Rest=40.f,MostStill=25.f;
        // Wanted: the squad is apart. Ahead: this one is the one the others come to. Left: how far it has to go.
        bool Update(bool Wanted,bool Ahead,double Left,float DT){
            if(Off>0){Off-=DT;Best=1.e12;Wait=Still=0;return false;}
            if(!Wanted){Best=1.e12;Wait=Still=0;return false;}
            if(Ahead){Wait+=DT;if(Wait>=MostWait){Off=Rest;return false;}return true;}
            if(Left<Best-300.){Best=Left;Still=0;}else Still+=DT;
            if(Still>=MostStill){Off=Rest;return false;}
            return true;
        }
    };
}

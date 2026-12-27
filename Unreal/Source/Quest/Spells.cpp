#include "Meadow.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AMeadowHUD::SpellEffects()
{
    using namespace Meadow;
    const bool Casting = HurtTime > .13 && HurtTime < .57 && BeastRig->GetBoneIndex(TEXT("Gem")) != INDEX_NONE &&
                         BeastRig->GetBoneIndex(TEXT("Channel")) != INDEX_NONE;
    // Inferno Heart and Last Pyre cast from a swirling body. The back
    // plumes move on their own bones, well away from the casting hand.
    const bool Plumes = Shape.Cast == Bestiary::Casting::Cinder && BeastRig->GetBoneIndex(TEXT("Smoke3Near")) != INDEX_NONE;
    if (!Casting && !Plumes)
        return;
    Mesh Ray(false);
    if (Plumes)
    {
        const V Vortex = Bestiary::Joint(BeastRig, TEXT("Vortex")).GetLocation();
        const double Scale = LiveCue.Size;
        for (int S : {-1, 1})
        {
            const V Root = Bestiary::Joint(BeastRig, S < 0 ? TEXT("Smoke3Near") : TEXT("Smoke3Far")).GetLocation();
            const V Back = (Root - Vortex).GetSafeNormal2D();
            Ray.Burn(Root + Back * (8. * Scale), V(0, 19, 0) * Scale, (Back * 27. + V(0, 0, 51)) * Scale,
                     Mesh::Fuel::Torch, S * 3.7, .83);
        }
    }
    if (Casting)
        CastSpell(Ray, BeastRig->GetBoneLocation(TEXT("Gem")));
    Ray.Apply(Spell, Surface, WorldFire);
    Spell->SetVisibility(true);
}

// Each effect starts from this frame's hand or focus. All heads reach the
// guard on the same contact frame. The simulation has already resolved it.
void AMeadowHUD::CastSpell(Meadow::Mesh &Ray, FVector Mouth)
{
    using namespace Meadow;
    using Kind = Bestiary::Casting;
    const Kind Art = Shape.Cast;
    const bool Flame = Art == Kind::Cinder, Crystal = Art == Kind::Prism;
    const bool AirWave = Art == Kind::Wind, Static = Art == Kind::Lightning;
    const bool Dark = Art == Kind::Void, Strand = Art == Kind::Thread;
    const uint32 Tint = Flame ? 0xff4c0e : Crystal ? 0xce64ff : AirWave ? 0x4af0af :
                        Static ? 0x507bff : Dark ? 0x7f28ff : Strand ? 0xf4902e : 0x32cdd6;
    const Finish Glow(Tint, .87, 0, 2.48);
    const Finish Core(Flame ? 0xffe163 : Crystal ? 0xffbbff : Strand ? 0xffe2ab : 0xceffff,.89,0,4.21);
    const Finish Trace(Tint,.76,0,.76);
    const V End(-53,-82,131);
    const double T = HurtTime;
    auto Ease = [T](double Low, double High){return FMath::SmoothStep(Low,High,T);};
    const double Charge = Ease(.101,.246)*(1-Ease(.285,.397));
    const double Flyer = Ease(.211,ContactTime);
    const double Tail = Ease(.314,.558);
    const double Hot = Ease(.142,.258)*(1-Tail);
    const V Across(0,1,0), Up(0,0,1), Depth(1,0,0);
    const V K = (End-Mouth).GetSafeNormal();
    const V Side = (Depth ^ K).GetSafeNormal();
    const double Flight = sin(Flyer*UE_DOUBLE_PI);
    // The Unmaker tears a low arc under Rowan's guard. Sample both the
    // dark core and the departing ribbons on it, including the clipped tail.
    const bool Sever = Dark && Shape.Mesh && FCString::Strcmp(Shape.Mesh, TEXT("TheUnmaker")) == 0;
    auto FlightPath = [&](double U) {
        return FMath::Lerp(Mouth, End, U) - Up * (Sever ? 66. * sin(UE_DOUBLE_PI * U) : 0.);
    };
    const V Tip = FlightPath(Flyer);

    // Rings form perpendicular to the cast, while the tip stays in the
    // camera plane to keep the trajectory clear of the hand and the face.
    auto Ring = [&](V Base, V U, V W, double Angle, double Arc, double Radius, Finish Dye) {
        V Prev = Base + U*cos(Angle) + W*sin(Angle);
        for (int J=1;J<=23;++J)
        {
            const double A = Angle + Arc*J/23;
            const V B = Base + U*cos(A) + W*sin(A);
            Ray.Stem(Prev,B,Radius*(1-(J-1)/24.),Radius*(1-J/24.),Dye,6);
            Prev=B;
        }
    };
    if (Charge>.001)
    {
        Ray.Oval(Mouth,V(17,17,21)*Charge,Glow,14,true);
        if (AirWave || Dark || Static || Strand)
            for (int S : {-1,1})
                Ring(Mouth, Across*Charge*34, Up*Charge*31, Clock*18+(S<0?0:UE_DOUBLE_PI),
                     2.37,2.4,S<0?Core:Trace);
    }
    if (Flyer - Tail > .002)
    {
        if (Art == Kind::Origin)
        {
            // The last strike winds all six colors back into a single thread.
            constexpr uint32 Light[] = {0xff782c,0x60d9ff,0xc494ff,0xff8591,0x6bffcb,0xffdb56};
            for(int J=0; J<6; ++J)
            {
                V Prev = FMath::Lerp(Mouth,End,Tail);
                for(int I=1; I<=19; ++I)
                {
                    const double U=FMath::Lerp(Tail,Flyer,I/19.);
                    const double A=U*8.4+Clock*27+J*UE_DOUBLE_PI/3.;
                    const V B=FMath::Lerp(Mouth,End,U)+V(cos(A),0,sin(A))*(51*sin(U*UE_DOUBLE_PI));
                    Ray.Stem(Prev,B,2.4,2.4,Finish(Light[J],.77,0,2.21),6);
                    Prev=B;
                }
            }
            Ray.Stem(FMath::Lerp(Mouth,End,Tail),Tip,4*Hot,6*Hot,Finish(0xffedaa,.7,0,4.3),8);
        }
        else if (Flame)
        {
            // A rising cinder follows a ballistic arc and sheds sparks.
            auto Arc = [&](double U) {return FMath::Lerp(Mouth,End,U) + Up*(31*sin(UE_DOUBLE_PI*U));};
            const V FlameTip = Arc(Flyer);
            const double Size = FMath::Max(.14,Hot);
            // The head still follows the exact combat arc. Sweep two
            // tongues back along its chord, never beyond the released tail.
            for (int J = 0; J < 2; ++J)
            {
                const V Wake = Arc(FMath::Lerp(Flyer, Tail, J ? .63 : 1.)) - FlameTip;
                const V AcrossWake = (Depth ^ Wake).GetSafeNormal();
                Ray.Burn(FlameTip + AcrossWake * (J ? 8. : -4.) * Size, AcrossWake * ((J ? 25. : 37.) * Size),
                         Wake + Up * (J ? -4. : 9.) * Flight, Mesh::Fuel::Torch, J + .94, J ? .72 : .96);
            }
            for (int J = 0; J < 5; ++J)
            {
                const double U = FMath::Frac(J * .618 + T * 3.);
                const V At = Arc(FMath::Lerp(Flyer, Tail, U)) + Up * (U * (24. + 18. * cos(J * 4.2)));
                Ray.Oval(At, V((2.8 - 1.7 * U) * Size), Core, 7);
            }
            Ray.Oval(FlameTip,V(17,22,18)*Size,Glow,14,true);
            Ray.Oval(FlameTip-Depth*(13*Size),V(8,13,12)*Size,Core,12,true);
        }
        else if (Crystal)
        {
            // Three prism splinters open out, then meet at Rowan's guard.
            for (int J : {-1,0,1})
            {
                const double Spread = J*59.;
                auto Rail = [&](double U){return FMath::Lerp(Mouth,End,U)+Side*(Spread*sin(UE_DOUBLE_PI*U));};
                const V B = Rail(Flyer);
                V Prev = Rail(Tail);
                for(int I=1; I<=13; ++I)
                {
                    const V C = Rail(FMath::Lerp(Tail,Flyer,I/13.));
                    Ray.Stem(Prev,C,1.8,1.8,J==0?Core:Glow,5);
                    Prev=C;
                }
                V D = (K+Side*J*cos(Flyer*UE_DOUBLE_PI)*.65).GetSafeNormal();
                Ray.Stem(B-D*21*Hot,B,0.,(J==0?14:9)*Hot,Trace,5);
                Ray.Stem(B,B+D*19*Hot,(J==0?14:9)*Hot,0.,J==0?Core:Glow,5);
            }
        }
        else if (AirWave)
        {
            // A pressure wave sheds two thinner wakes as it crosses.
            for (int J=0;J<3;++J)
            {
                double U = FMath::Lerp(Flyer,Tail,J*.34);
                V B = FMath::Lerp(Mouth,End,U);
                double R = (33+47*Flight)*(1-.25*J);
                for (int S : {-1,1})
                    Ring(B-K*(R*.44),K*R*.44,Side*R,0,S*1.96,Hot*(6-J),J==0?Core:Glow);
            }
        }
        else if (Static)
        {
            for(int S : {-1,1})
            {
                V Prev = Mouth;
                for (int J=1;J<=12;++J)
                {
                    double U = J/12.;
                    V B = FMath::Lerp(Mouth, Tip, U) + Side*((17*sin(J*11.1+T*142+S)+9*S)*sin(U*UE_DOUBLE_PI));
                    Ray.Stem(Prev,B,2.6*Hot,2.3*Hot,S<0?Glow:Core,5);
                    if (J%5==2)
                    {
                        V C=B+Side*27*S+K*8;
                        Ray.Stem(B,C,1.3,1.,Glow,5);
                        Ray.Stem(C,C+K*14+Side*S*16,1.,.01,Core,5);
                    }
                    Prev=B;
                }
            }
        }
        else
        {
            for(int J=-1;J<=1;++J)
            {
                V Prev = FlightPath(Tail);
                for (int I=1; I<=20; ++I)
                {
                    const double U = FMath::Lerp(Tail,Flyer,I/20.);
                    const double Theta = Clock*21+U*(Strand?18:9);
                    const double Rise = (Strand?23:17)*sin(UE_DOUBLE_PI*U);
                    const V B = FlightPath(U) + V(cos(Theta)*J,0,.63+sin(Theta)*J)*Rise;
                    Ray.Stem(Prev,B,J?1.5:Strand?1.:3.4,J?1.4:Strand?1.:3.4,J?Glow:Core,6);
                    Prev=B;
                }
            }
            if(Dark)
            {
                Ring(Tip,Across*30*Hot, Up*31*Hot,T*26,5.78,6*Hot,Glow);
                Ray.Oval(Tip,V(19,23,22)*Hot,Finish(0x1d0537,.83,0,.35),18,true);
            }
        }
    }
}

// A brief glint stays on the weapon edge. Chips leave it in the direction
// the bone was travelling, losing speed and falling independently of the
// hands. A held screenshot and a running scene sample the same curve.
void AMeadowHUD::StrikeSparks(double Age, bool Player)
{
    using namespace Meadow;
    const bool Strong = Player && Critical;
    const auto &Direction = Player ? BladeTrace.Direction : MonsterTrace.Direction;
    const double Angle = Direction.IsNearlyZero() ? (Player ? -.9 : 3.47) : atan2(Direction.Z, Direction.Y);
    const double Scale = Strong ? 1.25 : 1.;
    auto Ray = [](double A) {return V(0, cos(A), sin(A));};
    FRandomStream Chips(924+LastEncounter%163+int(Player)*41);
    Mesh Burst(false);
    const Finish Light(0xfff4cc,.74,0,7.2);
    const Finish Hot(Strong ? 0xffc13a : Player ? 0xff9d33 : 0xff6c29,.65,0,3.9);
    const Finish Cold(Player ? 0xe97423 : 0xd13420,.78,0,1.49);
    const double K = 1-FMath::SmoothStep(.022,.115,Age);
    const double Lance = Scale*(.76+.24*sin(Age*42))*K;
    if(Lance>.001){
        Burst.Oval(V::ZeroVector,V(4.8,8.4,8.4)*Lance,Light,10,true);
        const V Out = Ray(Angle), Up = Ray(Angle+UE_DOUBLE_PI*.5);
        Burst.Stem(V::ZeroVector,Out*(48*Lance),3.2*Lance,.02,Light,6);
        Burst.Stem(V::ZeroVector,-Out*(33*Lance),1.9*Lance,.02,Hot,6);
        for(int S:{-1,1})
            Burst.Stem(V::ZeroVector,Up*(24*Lance*S),2.28*Lance,.02,Light,5);
    }
    for(int I=0;I<(Strong?22:15);++I){
        const double Swing = Angle+(I%4==0?2.91:0.) + Chips.FRandRange(-1.11,1.03);
        const double Speed = Chips.FRandRange(182,514);
        const double Size = Chips.FRandRange(.92,2.26);
        const double Plane = Chips.FRandRange(-.24,.17);
        const double Life = Chips.FRandRange(.115,.236);
        if(Age>=Life)continue;
        auto Arc = [&](double T){
            return (Ray(Swing)+V(Plane,0,0))*Scale*(3.+Speed*T*(1.-1.73*T))-V(0,0,451*T*T);
        };
        const double Ease = 1-Age/Life;
        const auto Current=Arc(Age+.008);
        const auto Tail=Arc(FMath::Max(.0,Age-.055*Ease));
        const Finish Paint=I%4==0 && Age<.091?Light : Age<.13?Hot:Cold;
        Burst.Stem(Tail,Current,.08,Size*Ease,Paint,4);
        Burst.Stem(Current,Current+.31*(Current-Tail),Size*Ease,.01,Paint,4);
    }
    Burst.Apply(Player ? Sparks : CounterSparks,Surface);
}

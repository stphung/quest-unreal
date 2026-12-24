// Periodic shadow masks for the road light. This is an offline generator.
// c++ -std=c++17 -O2 sunbreak.cpp -o sunbreak
// ./sunbreak ../Art/Surfaces/Sunbreak.tga
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace
{
constexpr int N = 512;
constexpr double Tau = 6.283185307179586;
using std::sin;
using std::cos;
using std::abs;

using Field = std::array<double, N * N>;
Field Canopy, Cloud, Wind;
uint32_t Seed = 8303;
double Draw()
{
    Seed = 1664525u * Seed + 1013904223u;
    return double(Seed >> 8) / 16777216.;
}
double Saturate(double T) { return std::clamp(T, 0., 1.); }

int Index(int X, int Y) { return (Y & (N-1))*N + (X & (N-1)); }

double Smooth(double T)
{
    T = Saturate(T);
    return T*T*(3. - 2.*T);
}

// A soft-edged shadow. Both branches and narrow pointed leaf shapes use
// the same penumbra in world space. Tall, distant limbs cast softer edges.
void Mark(double X, double Y, double Radius, double Ratio, double Angle, double Blur, double Strength)
{
    const double C=cos(Angle), S=sin(Angle);
    const int Size=int(Radius+Blur+2.);
    for (int J=int(Y)-Size; J<=int(Y)+Size; ++J)
        for (int I=int(X)-Size; I<=int(X)+Size; ++I)
        {
            const double Along = ((I-X)*C + (J-Y)*S)/Radius;
            if (abs(Along)>1.+Blur/Radius) continue;
            const double Across = (J-Y)*C - (I-X)*S + .105*Along*Along*Radius;
            const double Distance = std::sqrt(Across*Across+Along*Along*Radius*Radius*Ratio*Ratio);
            const double Mask = Strength*Smooth(.5 + (Radius*Ratio-Distance)/(2.*Blur));
            auto &V=Canopy[Index(I,J)];
            V+=Mask*(1.-V);
        }
}
void Branch(double X, double Y, double Angle, double Size, int Order)
{
    double EndX=X, EndY=Y;
    const double Bend=(Draw()-.5)*.7;
    for (int J=0; J<5; ++J)
    {
        double A=Angle+Bend*J/4.;
        double Length=Size*.2;
        Mark(EndX+Length*cos(A)*.5,EndY+Length*sin(A)*.5,Length*.68,
             .22+.048*Order,A,3.3,.77);
        EndX += cos(A)*Length;
        EndY += sin(A)*Length;
    }
    if (Order==0)
    {
        for (int J=0; J<13; ++J)
        {
            double R=Draw()*34., A=Draw()*Tau;
            const double Length=8.+Draw()*11.;
            // Keep the seeded sequence independent of argument evaluation order.
            const double Ratio=.33+Draw()*.26;
            const double AngleOffset=A-.56+Draw();
            const double Blur=2.8+Draw()*3.2;
            const double Strength=.59+Draw()*.32;
            Mark(EndX+R*cos(A),EndY+R*sin(A),Length,Ratio,AngleOffset,Blur,Strength);
        }
    }
    else
    {
        Branch(EndX,EndY,Angle+Bend+Draw()*.64,Size*.71,Order-1);
        const double OtherAngle=Angle+Bend-.32-Draw()*.63;
        const double OtherSize=Size*(.53+Draw()*.18);
        Branch(EndX,EndY,OtherAngle,OtherSize,Order-1);
        if (Order>1) Branch(X+.59*(EndX-X),Y+.59*(EndY-Y),Angle+1.1,Size*.55,Order-2);
    }
}
void Wash(Field &Map, int Count, double Amount)
{
    std::array<double,64*64> Batch{};
    for (int I=0; I<Count*Count; ++I) Batch[I]=Draw()-.5;
    auto G=[&](int X,int Y){return Batch[(Y%Count)*Count+X%Count];};
    for (int J=0; J<N; ++J)
        for (int I=0; I<N; ++I)
        {
            double U=double(I*Count)/N,V=double(J*Count)/N;
            int A=int(U),B=int(V);
            double X=Smooth(U-A),Y=Smooth(V-B);
            Map[Index(I,J)]+=Amount*((1-Y)*((1-X)*G(A,B)+X*G(A+1,B))
                                    +Y*((1-X)*G(A,B+1)+X*G(A+1,B+1)));
        }
}

// The difference between the two nearest distorted wave centres gives
// a thin bright caustic. Two rotated copies travel against one another.
double Lens(double U, double V)
{
    const double A=U*Tau,B=V*Tau;
    U=8*U+.25*cos(2*A-3*B)+.21*sin(5*B+A)+.085*cos(6*A+7*B);
    V=8*V+.32*sin(2*B+2*A)+.12*cos(4*A-3*B)+.062*sin(5*A-6*B);
    double D0=8., D1=8.;
    for (int J=int(floor(V))-1; J<=int(floor(V))+1; ++J)
        for (int I=int(floor(U))-1; I<=int(floor(U))+1; ++I)
        {
            double X=U-I-.5-.34*sin((I+J*3)*Tau/8);
            double Y=V-J-.5-.31*cos((I*3-J)*Tau/8);
            double D=std::sqrt(X*X+Y*Y);
            if (D<D0) { D1=D0; D0=D; }
            else D1=std::min(D,D1);
        }
    return .26*Smooth(1.-(D1-D0)*3.9) + .74*Smooth(1.-(D1-D0)*11.);
}
unsigned char Byte(double X)
{
    return static_cast<unsigned char>(std::round(Saturate(X)*255.));
}
}

int main(int argc, char **argv)
{
    if (argc!=2) return 2;
    for (int I=0; I<12; ++I)
    {
        const double X=Draw()*N,Y=Draw()*N;
        const double Angle=Draw()*Tau,Length=56+Draw()*41;
        Branch(X,Y,Angle,Length,3);
    }
    for (int I=0; I<320; ++I)
    {
        double X=Draw()*N,Y=Draw()*N,A=Draw()*Tau;
        Mark(X,Y,10+Draw()*12,.41,A,4.9,.63);
    }
    for (auto *Map : {&Cloud,&Wind})
    {
        Wash(*Map,4,.70); Wash(*Map,9,.43); Wash(*Map,22,.20); Wash(*Map,47,.07);
    }
    std::FILE *File=std::fopen(argv[1],"wb");
    if (!File) return 1;
    const unsigned char Header[18]={0,0,2,0,0,0,0,0,0,0,0,0,N%256,N/256,N%256,N/256,32,40};
    if (std::fwrite(Header,1,18,File)!=18) return 1;
    for (int J=0; J<N; ++J)
        for (int I=0; I<N; ++I)
        {
            const int T=Index(I,J);
            const unsigned char BGRA[4]={
                Byte(Lens(double(I)/N,double(J)/N)), Byte(.5+Cloud[T]),
                Byte(Canopy[T]), Byte(.5+Wind[T])};
            if (std::fwrite(BGRA,1,4,File)!=4) return 1;
        }
    return std::fclose(File)!=0;
}

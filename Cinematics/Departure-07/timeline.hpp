// Integrate a smooth change of speed. Outside the blend this is exactly
// max(t-centre,0), so all subsequent score and caption cues stay locked.
float changeOfRate(float t,float centre,float half){
 float x=sat((t-centre+half)/(half*2.f));
 return t>=centre+half?t-centre:half*x*x*x*(2-x);
}
float sceneClock(float t){
 if(t<18)return t*(2.f/3.f);
 if(t>=35.36f)return t-12;
 if(t>=26.46f)return 20+(t-26)/3+changeOfRate(t,35,.36f)*(2.f/3.f);
 return t-6-changeOfRate(t,26,.46f)*(2.f/3.f);
}
void filmFrame(float t){
 filmTime=t;material=Surface::Auto;
 const float action=sceneClock(t);
 launchTime=-1;
 if(t>=55&&t<81.f)launchSequence(t);
 else scene(t>=81.f?action-18:action);
 T=t;
}
struct Cue{float start,end; const char *line;};
Cue cues[]={
{1.05,5.75,"The Origin Thread has spoken."},{6.17,11.12,"This branch of Yggdrasil is dying."},{11.5,17.71,"Everything you built was preparation for this moment."},
{18.5,22.6,"The Loom unweaves itself."},{23,28.33,"Twenty-eight patterns unspool into something new."},{29.14,34.66,"Woven fate becomes woven hull."},
{35.1,39.65,"Reality folds. The Deep's roots become a keel."},{39.87,45.52,"Haven's stones become ballast. The forge becomes an engine."},{45.74,50,"A vessel takes shape from everything you were."},
{50.2,53.57,"A signal from 10,000 light-years away."},{53.76,58.12,"A living branch. The last hope of a dying tree."},{76.48,79.86,"The Vessel launches into the void."}};

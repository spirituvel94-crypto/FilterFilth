#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
using namespace juce;

static const char* KNAMES[9]={"Cutoff","Reso","Depth","Drive","Glide","Follow","Stereo","Mix","Output"};
static const char* CNAMES[7]={"Type","Shape","Polarity","Rate","Slope","Turn Every","Turn Side"};
static StringArray choices(int c){
  static const char* L[7]={"Low Pass,High Pass,Band Pass,Notch,Peak,Comb,Vowel,Phaser","Steps,Sine,Triangle,Saw Up,Saw Down,Square,Random,Bounce",
    "Up,Bipolar,Down","1/4,1/8,1/8T,1/16,1/16T,1/32","12 dB,24 dB","1 beat,2 beats,4 beats,8 beats,16 beats","Off,A,B"};
  return StringArray::fromTokens(L[c],",",""); }
static String pid(int i){ return "p"+String(i); }
static float presetValue(int n,int i){
  const auto& q=ff::P[n];
  if(i<8) return (q.k[i]-'0')/9.f;
  if(i>=ff::TYPE && i<=ff::SLOPE) return (float)(q.c[i-ff::TYPE]-'0');
  if(i>=ff::STEP && i<ff::STYPE){ const char ch=q.s[i-ff::STEP]; return ch>='0'&&ch<='9'?(ch-'0')/9.f:0.f; }
  if(i>=ff::STYPE) return (float)(q.t[i-ff::STYPE]-'0');
  return 0.f; }

class Proc : public AudioProcessor {
public:
  AudioProcessorValueTreeState state; ff::Engine eng; std::atomic<float>* raw[ff::NP]; int program=0;
  static AudioProcessorValueTreeState::ParameterLayout layout(){
    AudioProcessorValueTreeState::ParameterLayout l;
    for(int i=0;i<ff::NP;++i){
      if(i>=ff::TYPE && i<=ff::SIDE){ const int d=i<=ff::SLOPE?(int)presetValue(0,i):(i==ff::TURN?2:0);
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{pid(i),1},CNAMES[i-ff::TYPE],choices(i-ff::TYPE),d)); }
      else if(i>=ff::STYPE){ l.add(std::make_unique<AudioParameterChoice>(ParameterID{pid(i),1},"Step Type "+String(i-ff::STYPE+1),
        StringArray{"Main","LP","HP","BP","Notch","Peak","Comb","Vowel","Phaser"},(int)presetValue(0,i))); }
      else { const String nm=i<9?String(KNAMES[i]):"Step "+String(i-ff::STEP+1);
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{pid(i),1},nm,NormalisableRange<float>(0.f,1.f),i==ff::OUTGAIN?.75f:presetValue(0,i))); } }
    return l; }
  Proc():AudioProcessor(BusesProperties().withInput("In",AudioChannelSet::stereo(),true).withOutput("Out",AudioChannelSet::stereo(),true)),
    state(*this,nullptr,"S",layout()){ for(int i=0;i<ff::NP;++i) raw[i]=state.getRawParameterValue(pid(i)); }
  void set(int i,float v){ auto* q=state.getParameter(pid(i)); q->setValueNotifyingHost(q->convertTo0to1(v)); }
  void load(int n){ program=jlimit(0,ff::NPRE-1,n);
    for(int i=0;i<ff::NP;++i) if(i!=ff::OUTGAIN && i!=ff::TURN && i!=ff::SIDE) set(i,presetValue(program,i)); }
  void prepareToPlay(double s,int) override { eng.prepare(s); }
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout& l) const override {
    const auto o=l.getMainOutputChannelSet(); return o==l.getMainInputChannelSet() && (o==AudioChannelSet::stereo()||o==AudioChannelSet::mono()); }
  void processBlock(AudioBuffer<float>& buf,MidiBuffer&) override {
    ScopedNoDenormals nd;
    for(int i=0;i<ff::NP;++i) eng.p[i]=raw[i]->load();
    float bpm=190;
    if(auto* h=getPlayHead()) if(auto pos=h->getPosition()){
      if(auto b=pos->getBpm()) bpm=jmax(40.f,(float)*b);
      if(pos->getIsPlaying()) if(auto q=pos->getPpqPosition()) eng.beats=jmax(0.0,*q); }
    const int n=buf.getNumSamples();
    if(buf.getNumChannels()>1) eng.process(buf.getWritePointer(0),buf.getWritePointer(1),n,bpm);
    else if(buf.getNumChannels()==1){ float* m=buf.getWritePointer(0); float copy[256];
      for(int s=0;s<n;s+=256){ const int len=jmin(256,n-s); for(int i=0;i<len;++i) copy[i]=m[s+i]; eng.process(m+s,copy,len,bpm); } }
  }
  AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const String getName() const override { return "Filter Filth"; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 1; }
  int getNumPrograms() override { return ff::NPRE; }
  int getCurrentProgram() override { return program; }
  void setCurrentProgram(int i) override { if(i!=program) load(i); }
  const String getProgramName(int i) override { return ff::P[jlimit(0,ff::NPRE-1,i)].name; }
  void changeProgramName(int,const String&) override {}
  void getStateInformation(MemoryBlock& d) override { auto s=state.copyState(); s.setProperty("program",program,nullptr); if(auto x=s.createXml()) copyXmlToBinary(*x,d); }
  void setStateInformation(const void* d,int s) override { if(auto x=getXmlFromBinary(d,s)){ auto t=ValueTree::fromXml(*x); program=(int)t.getProperty("program",0); state.replaceState(t); } }
};

static const Colour SLIME(0xff7dff1f), MOSS(0xff123a10), DARK(0xff041004);
struct Look : LookAndFeel_V4 {
  Look(){ setColour(ComboBox::backgroundColourId,DARK); setColour(ComboBox::outlineColourId,MOSS); setColour(ComboBox::textColourId,SLIME);
    setColour(ComboBox::arrowColourId,SLIME); setColour(PopupMenu::backgroundColourId,DARK); setColour(PopupMenu::textColourId,SLIME);
    setColour(PopupMenu::highlightedBackgroundColourId,MOSS); setColour(TextButton::buttonColourId,MOSS); setColour(Label::textColourId,Colour(0xffc8ffb0)); }
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float,float,Slider&) override {
    const float d=(float)jmin(w,h)-6; const Rectangle<float> r(x+(w-d)*.5f,y+(h-d)*.5f,d,d);
    g.setColour(DARK); g.fillEllipse(r);
    { Graphics::ScopedSaveState save(g); Path clip; clip.addEllipse(r); g.reduceClipRegion(clip);
      const float top=r.getBottom()-d*v; Path liq; liq.startNewSubPath(r.getX(),r.getBottom());
      for(int i=0;i<=16;++i) liq.lineTo(r.getX()+d*i/16.f, top+std::sin(i*.8f+v*25)*2.5f);
      liq.lineTo(r.getRight(),r.getBottom()); liq.closeSubPath();
      g.setGradientFill(ColourGradient(SLIME,r.getX(),top,Colour(0xff0b6b22),r.getX(),r.getBottom(),false)); g.fillPath(liq); }
    g.setColour(SLIME); g.drawEllipse(r,2.f);
    g.setColour(Colours::white); g.setFont(FontOptions(13.f,Font::bold)); g.drawText(String(roundToInt(v*100)),r.toNearestInt(),Justification::centred); }
};

class Ed : public AudioProcessorEditor, private Timer {
  Proc& pr; Look look; Slider k[9]; ComboBox c[7], box; Label kl[9], cl[7]; TextButton prev{"<"}, next{">"};
  std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> ka[9];
  std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> ca[7];
public:
  Ed(Proc& p):AudioProcessorEditor(p),pr(p){
    setLookAndFeel(&look);
    for(int i=0;i<9;++i){ k[i].setSliderStyle(Slider::RotaryVerticalDrag); k[i].setTextBoxStyle(Slider::NoTextBox,false,0,0); addAndMakeVisible(k[i]);
      ka[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(pr.state,pid(i),k[i]);
      kl[i].setText(KNAMES[i],dontSendNotification); kl[i].setJustificationType(Justification::centred); addAndMakeVisible(kl[i]); }
    for(int i=0;i<7;++i){ c[i].addItemList(choices(i),1); addAndMakeVisible(c[i]);
      ca[i]=std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(pr.state,pid(ff::TYPE+i),c[i]);
      cl[i].setText(CNAMES[i],dontSendNotification); cl[i].setJustificationType(Justification::centred); addAndMakeVisible(cl[i]); }
    for(int i=0;i<ff::NPRE;++i) box.addItem(ff::P[i].name,i+1);
    box.setSelectedId(pr.program+1,dontSendNotification);
    box.onChange=[this]{ pr.load(box.getSelectedId()-1); };
    prev.onClick=[this]{ pr.load((pr.program+ff::NPRE-1)%ff::NPRE); };
    next.onClick=[this]{ pr.load((pr.program+1)%ff::NPRE); };
    addAndMakeVisible(box); addAndMakeVisible(prev); addAndMakeVisible(next);
    setSize(760,500); startTimerHz(30); }
  ~Ed() override { setLookAndFeel(nullptr); }
  void timerCallback() override { if(box.getSelectedId()!=pr.program+1) box.setSelectedId(pr.program+1,dontSendNotification); repaint(0,44,760,290); }
  float val(int i) const { return pr.raw[i]->load(); }
  void paint(Graphics& g) override {
    g.fillAll(Colour(0xff071a07));
    g.setColour(SLIME); g.setFont(FontOptions(28.f,Font::bold)); g.drawText("FILTER FILTH",14,6,230,32,Justification::left);
    for(int i=0;i<9;++i){ const float x=20+i*22.f, len=4+(float)((i*7)%9); g.fillRoundedRectangle(x,35,4,len,2); }
    const Rectangle<float> d(10,48,740,166); g.setColour(DARK); g.fillRoundedRectangle(d,10);
    g.setColour(MOSS); for(int hz:{100,1000,10000}){ const float x=d.getX()+d.getWidth()*std::log10(hz/20.f)/3.f; g.drawVerticalLine((int)x,d.getY(),d.getBottom()); }
    { Graphics::ScopedSaveState save(g); g.reduceClipRegion(d.toNearestInt());
      Path curve; for(int i=0;i<=370;++i){ const float hz=20*std::pow(1000.f,i/370.f);
        const float db=20*std::log10(pr.eng.response(hz)+1e-5f), y=d.getY()+d.getHeight()*(24-db)/72.f, x=d.getX()+i*2.f;
        if(i==0) curve.startNewSubPath(x,y); else curve.lineTo(x,y); }
      Path fill=curve; fill.lineTo(d.getRight(),d.getBottom()+4); fill.lineTo(d.getX(),d.getBottom()+4); fill.closeSubPath();
      g.setGradientFill(ColourGradient(SLIME.withAlpha(.55f),0,d.getY(),SLIME.withAlpha(.03f),0,d.getBottom(),false)); g.fillPath(fill);
      g.setColour(SLIME); g.strokePath(curve,PathStrokeType(2.5f)); }
    static const char* TN[9]={"-","LP","HP","BP","NT","PK","CB","VW","PH"};
    int now=0; for(int t=1;t<8;++t) if(pr.eng.weight[t]>pr.eng.weight[now]) now=t;
    g.setColour(Colours::white); g.setFont(FontOptions(14.f,Font::bold));
    g.drawText(choices(0)[now]+"  "+String(roundToInt(pr.eng.vF))+" Hz",20,54,300,18,Justification::left);
    const int shape=(int)val(ff::SHAPE);
    for(int i=0;i<16;++i){ const float x=10+i*46.25f;
      const float v=shape==0?val(ff::STEP+i):pr.eng.shapeAt(shape,i+.01);
      g.setColour(i==pr.eng.curStep?Colour(0xff2a6a1a):DARK); g.fillRect(x+1,222.f,44.f,84.f);
      g.setColour(shape==0?SLIME:SLIME.withAlpha(.45f)); g.fillRect(x+4,306-v*80-3,38.f,v*80+3);
      const int t=(int)val(ff::STYPE+i); g.setColour(t>0?SLIME:MOSS); g.fillRoundedRectangle(x+3,310,40,20,5);
      g.setColour(t>0?Colours::black:SLIME); g.drawText(TN[t],(int)x+3,310,40,20,Justification::centred); }
  }
  void draw(const MouseEvent& e){
    const int i=(int)((e.position.x-10)/46.25f); if(i<0||i>15||e.getMouseDownY()<222||e.getMouseDownY()>=308) return;
    if((int)val(ff::SHAPE)!=0){ for(int j=0;j<16;++j) pr.set(ff::STEP+j,pr.eng.shapeAt((int)val(ff::SHAPE),j+.01)); pr.set(ff::SHAPE,0); }
    pr.set(ff::STEP+i,jlimit(0.f,1.f,(306-e.position.y)/80.f)); repaint(); }
  void mouseDown(const MouseEvent& e) override {
    if(e.y>=310&&e.y<330){ const int i=(int)((e.position.x-10)/46.25f);
      if(i>=0&&i<16){ const int t=(int)val(ff::STYPE+i); pr.set(ff::STYPE+i,(float)((t+(e.mods.isRightButtonDown()?8:1))%9)); repaint(); } }
    else draw(e); }
  void mouseDrag(const MouseEvent& e) override { draw(e); }
  void resized() override {
    prev.setBounds(466,10,30,26); box.setBounds(500,10,216,26); next.setBounds(720,10,30,26);
    for(int i=0;i<7;++i){ cl[i].setBounds(10+i*106,336,102,16); c[i].setBounds(12+i*106,354,100,26); }
    for(int i=0;i<9;++i){ k[i].setBounds(16+i*82,388,72,80); kl[i].setBounds(11+i*82,470,82,18); } }
};
AudioProcessorEditor* Proc::createEditor(){ return new Ed(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){ return new Proc(); }

#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Music.h"

namespace rubler::ui
{
using namespace juce;
inline const Colour bg(0xff19191c), panel(0xff2a2a2f), edge(0xff424249), field(0xff202024);
inline const Colour white(0xfff1f0f3), dim(0xffa4a4b0), coral(0xffff7685), aqua(0xff44dad1);
inline const Colour mint(0xffc7ea77), gold(0xffffda97), lilac(0xffc6afff);
inline constexpr int W = 1180, H = 740, top = 112;
using R = Rectangle<int>;
inline Font font(float size, bool bold = false)
{
    return Font(FontOptions(size, bold ? Font::bold : Font::plain));
}
inline void text(Graphics& g, String s, R r, float size = 16, Colour colour = white,
                 bool bold = false, int justification = Justification::centredLeft)
{
    g.setFont(font(size, bold));
    g.setColour(colour);
    g.drawText(s, r, justification, true);
}
inline void label(Graphics& g, String s, int x, int y, int w, Colour colour = dim, float size = 15)
{
    text(g, s, {x,y,w,30}, size, colour);
}
inline void box(Graphics& g, R r, Colour colour, float rad = 8)
{
    g.setColour(colour); g.fillRoundedRectangle(r.toFloat(), rad);
}
inline void line(Graphics& g, int x1, int y1, int x2, int y2)
{
    g.setColour(edge); g.drawLine(float(x1), float(y1), float(x2), float(y2));
}
inline String note(int n) { return n < 0 ? String("-") : String(names[pc(n)]) + String(n / 12 - 1); }
inline void dot(Graphics& g, int x, int y, Colour c, float radius = 4)
{
    g.setColour(c);
    g.fillEllipse(x - radius, y - radius, 2 * radius, 2 * radius);
}
class Skin final : public LookAndFeel_V4
{
public:
    Skin()
    {
        setColour(ComboBox::backgroundColourId, field);
        setColour(ComboBox::textColourId, white);
        setColour(ComboBox::outlineColourId, Colours::transparentBlack);
        setColour(PopupMenu::backgroundColourId, field);
        setColour(PopupMenu::textColourId, white);
        setColour(PopupMenu::highlightedBackgroundColourId, edge);
        setColour(PopupMenu::highlightedTextColourId, white);
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour(Slider::textBoxTextColourId, white);
        setColour(Slider::textBoxBackgroundColourId, field);
        setColour(Slider::textBoxHighlightColourId, coral.withAlpha(0.35f));
        setColour(TextEditor::backgroundColourId, field);
        setColour(TextEditor::textColourId, white);
    }
    void drawButtonBackground(Graphics& g, Button& b, const Colour& c, bool hover, bool down) override
    {
        auto r = b.getLocalBounds().toFloat();
        g.setColour(c.brighter(down ? 0.18f : hover ? 0.085f : 0.f));
        if (b.getComponentID() == "tab")
            g.fillRoundedRectangle(r.withHeight(r.getHeight() + 8), 9);
        else g.fillRoundedRectangle(r, b.getHeight() > 45 ? 11.f : 6.f);
    }
    Font getTextButtonFont(TextButton& b, int h) override
    {
        return font(b.getComponentID() == "tab" ? 19.f : h >= 50 ? 17.f : 15.f, true);
    }
    void drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& boxToDraw) override
    {
        box(g, {0, 0, w, h}, boxToDraw.isMouseOver() ? field.brighter(0.06f) : field, 6);
        Path arrow;
        arrow.startNewSubPath(float(w - 18), h * 0.46f);
        arrow.lineTo(float(w - 14), h * 0.58f);
        arrow.lineTo(float(w - 10), h * 0.46f);
        g.setColour(dim); g.strokePath(arrow, PathStrokeType(1.6f));
    }
    Font getComboBoxFont(ComboBox&) override { return font(15.5f); }
    void positionComboBoxText(ComboBox& b, Label& l) override
    {
        l.setBounds(10, 0, b.getWidth() - 31, b.getHeight()); l.setFont(getComboBoxFont(b));
    }
    void drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float,
                          Slider::SliderStyle, Slider& slider) override
    {
        const auto c = slider.findColour(Slider::thumbColourId);
        float yy = float(y + h / 2);
        g.setColour(bg); g.fillRoundedRectangle(float(x), yy - 2, float(w), 4, 2);
        g.setColour(c); g.fillRoundedRectangle(float(x), yy - 2, std::max(0.f, pos - x), 4, 2);
        dot(g, int(pos), int(yy), c, slider.isMouseOverOrDragging() ? 7.f : 5.5f);
    }
};
inline void arc(Graphics& g, float x, float y, float radius, float a, float b, float thickness, Colour c)
{
    if (b <= a) return;
    Path p;
    p.addCentredArc(x,y,radius,radius,0,a,b,true);
    g.setColour(c);
    g.strokePath(p, PathStrokeType(thickness, PathStrokeType::curved, PathStrokeType::rounded));
}
inline void dial(Graphics& g, int x, int y, float value, int i, bool enabled, int radius = 55)
{
    auto c = i == 3 ? gold : coral;
    const String name = StringArray{"aaa","eee","ooo","env"}[i];
    dot(g, x,y,bg,float(radius + 4)); dot(g, x,y,panel,float(radius - 6));
    arc(g, float(x),float(y),float(radius),-2.14f,-2.14f + 4.28f * value,7,c);
    dot(g, x,y-15,field,9); dot(g,x,y-15, enabled ? c : edge,5.5f);
    text(g,name,{x-45,y-3,90,31},24,c,true,Justification::centred);
}
inline void wheel(Graphics& g, int cx, int cy, int r, int mask, int noteOn, float pitch,
                  const std::array<int,12>& counts, bool editing)
{
    constexpr auto angle = MathConstants<float>::twoPi / 12;
    const auto maxCount = std::max(1, *std::max_element(counts.begin(), counts.end()));
    auto circle = R(cx-r, cy-r, 2*r, 2*r).toFloat();
    dot(g,cx,cy,field,float(r));
    for (int j = 0; j < 12; ++j)
    {
        const bool active = noteOn >= 0 && pc(noteOn) == j;
        const bool allowed = (mask & (1 << j)) != 0;
        const float a = angle * j;
        Path slice;
        slice.addPieSegment(circle, a - angle * 0.49f, a + angle * 0.49f, 0.68f);
        g.setColour((editing && allowed) || active ? coral : (j % 2 == 0 ? Colour(0xff343439) : Colour(0xff2e2e33)));
        g.fillPath(slice);
        const int x = cx + int(0.835f * r * std::sin(a)), y = cy - int(0.835f * r * std::cos(a));
        text(g,names[j],{x-24,y-17,48,34},21,active || (editing && allowed) ? field : allowed ? white : Colour(0xff66666e),
             true,Justification::centred);
        if (editing && counts[size_t(j)] > 0)
            arc(g,float(cx),float(cy),float(r+7),a-0.21f,a+0.21f,4,
                lilac.withAlpha(0.3f + 0.7f * counts[size_t(j)] / maxCount));
    }
    for (int i = 3; i >= 1; --i) dot(g,cx,cy,field.brighter(0.014f * i), r * (0.32f + 0.11f * i));
    if (pitch >= 0)
    {
        Path beam;
        auto inner = circle.withSizeKeepingCentre(r * 1.28f,r * 1.28f);
        float a = std::fmod(pitch, 12.f) * angle;
        beam.addPieSegment(inner,a - 0.115f,a + 0.115f,0.27f);
        g.setGradientFill(ColourGradient(coral,cx + r * 0.62f * std::sin(a),cy - r * 0.62f * std::cos(a),
                                          coral.withAlpha(0.f),float(cx),float(cy),false));
        g.fillPath(beam);
    }
    dot(g,cx,cy,field,r*0.285f);
    auto centre = noteOn >= 0 ? note(noteOn) : editing ? String("Key") : String("Sing");
    text(g,centre,{cx-60,cy-21,120,42},noteOn >= 0 ? 26.f : 19.f,noteOn >= 0 ? coral : dim,true,Justification::centred);
}
inline const R keyboard {380,602,752,70};
inline bool black(int n) { return (0x54a & (1 << pc(n))) != 0; }
template<class Draw> void eachKey(Draw draw)
{
    float w = float(keyboard.getWidth()) / 28;
    for (int dark = 0; dark < 2; ++dark)
    {
        int count = 0;
        for (int n = 36; n < 84; ++n)
        {
            float x = keyboard.getX() + count * w;
            if (black(n) == bool(dark))
                draw(n, Rectangle<float>(x + (dark ? -0.31f*w : 1),float(keyboard.getY()),
                                         dark ? 0.62f*w : w-2,dark ? 43.f : 70.f));
            if (!black(n)) ++count;
        }
    }
}
} // namespace rubler::ui

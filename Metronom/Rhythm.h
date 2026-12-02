#pragma once

#include <QList>
#include <QString>
#include <QtTypes>

#include <array>
#include <atomic>

// One measure as the audio thread plays it: beats of ticks, built on the GUI thread.
namespace rhythm
{

inline constexpr qint32 maxBeats{12};
inline constexpr qint32 maxSubdivisions{12};
inline constexpr qint32 maxPolyrhythm{9};
inline constexpr qint32 maxTicks{(maxBeats * maxSubdivisions) + maxPolyrhythm};

enum class Level : quint8 {
    Silent = 0,
    Subdivision,
    Beat,
    Accent
};

struct Tick {
    double fraction{0.0}; // of the beat
    qint32 subdivision{0};
    Level level{Level::Silent};
    bool main{true}; // on the subdivision grid; false for a polyrhythm click between two of its ticks
    bool poly{false};
};

struct Beat {
    double pulses{1.0}; // in BPM units
    qint32 firstTick{0};
    qint32 tickCount{1};
};

struct Pattern {
    std::array<Tick, maxTicks> ticks{};
    std::array<Beat, maxBeats> beats{};
    double bpm{120.0};
    qint32 beatCount{1};
    qint32 playBars{1};
    qint32 muteBars{0};
};

struct Description {
    QList<qint32> groups; // units per beat
    QList<Level> levels;  // of each beat's first tick
    QList<bool> pattern;  // which ticks of a cycle sound
    double bpm{120.0};
    qint32 cycle{1};      // ticks per beat when the groups are equal, per unit otherwise
    qint32 swing{50};     // percent of a pair of ticks the first one lasts
    qint32 polyrhythm{0}; // clicks spread over the measure, 0 for none
    qint32 playBars{1};
    qint32 muteBars{0};
};

// Equal groups are felt as beats (the BPM counts them); unequal ones as units grouped in beats (the BPM counts units).
[[nodiscard]] bool uniform(const QList<qint32> &groups) noexcept;
// Every unit on its own first, then every split into twos and threes.
[[nodiscard]] QList<QList<qint32>> groupings(qint32 units);
[[nodiscard]] QList<qint32> defaultGrouping(qint32 numerator, qint32 denominator);
[[nodiscard]] QString groupingName(const QList<qint32> &groups);
void build(const Description &description, Pattern &pattern) noexcept;

// Single writer, single reader, neither ever waits: the writer fills back() and publishes it, the reader takes the
// newest published value with consume() and reads front() until its next consume().
template <typename T> class TripleBuffer
{
public:
    T &back() noexcept { return m_slots[m_back]; }
    const T &front() const noexcept { return m_slots[m_front]; }

    void publish() noexcept { m_back = m_middle.exchange(m_back | dirty) & index; }

    bool consume() noexcept
    {
        if ((m_middle.load() & dirty) == 0U) {
            return false;
        }
        m_front = m_middle.exchange(m_front) & index;
        return true;
    }

private:
    static constexpr quint8 dirty{0x4U};
    static constexpr quint8 index{0x3U};

    std::array<T, 3> m_slots{};
    std::atomic<quint8> m_middle{1U};
    quint8 m_back{0U};
    quint8 m_front{2U};
};

} // namespace rhythm

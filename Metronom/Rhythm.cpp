#include "Rhythm.h"

#include <QStringList>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <ranges>

namespace rhythm
{
namespace
{
constexpr double kEpsilon{1e-9};

double tickFraction(qint32 index, qint32 ticks, qint32 cycle, qint32 swing) noexcept
{
    const bool offbeat{cycle % 2 == 0 && (index % cycle) % 2 == 1};
    if (!offbeat) {
        return static_cast<double>(index) / ticks;
    }
    return (index - 1 + (2.0 * swing / 100.0)) / ticks;
}

Level tickLevel(const Description &description, qint32 cycle, qint32 beat, qint32 index) noexcept
{
    if (index == 0) {
        return description.levels.value(beat, Level::Beat);
    }
    return description.pattern.value(index % cycle, true) ? Level::Subdivision : Level::Silent;
}

// Marks the tick already at `fraction`, or inserts a polyrhythm-only one there.
void addPolyTick(Pattern &pattern, qint32 first, qint32 &end, double fraction) noexcept
{
    const auto begin{pattern.ticks.begin() + first};
    const auto last{pattern.ticks.begin() + end};
    const auto same{std::ranges::find_if(begin, last, [fraction](const Tick &tick) {
        return std::abs(tick.fraction - fraction) < kEpsilon;
    })};
    if (same != last) {
        same->poly = true;
        return;
    }
    if (end >= maxTicks) {
        return;
    }

    const auto position{std::ranges::upper_bound(begin, last, fraction, {}, &Tick::fraction)};
    std::move_backward(position, last, last + 1);
    *position = Tick{.fraction = fraction, .subdivision = -1, .level = Level::Silent, .main = false, .poly = true};
    ++end;
}
} // namespace

bool uniform(const QList<qint32> &groups) noexcept
{
    return std::ranges::adjacent_find(groups, std::ranges::not_equal_to{}) == groups.end();
}

QList<QList<qint32>> groupings(qint32 units)
{
    // splits[n]: the ways to write n as a sum of twos and threes.
    QList<QList<QList<qint32>>> splits(units + 1);
    splits[0].emplace_back();
    for (qint32 total{2}; total <= units; ++total) {
        for (const qint32 part : {2, 3}) {
            if (part > total) {
                continue;
            }
            for (QList<qint32> split : splits.at(total - part)) {
                split.emplace_back(part);
                splits[total].emplace_back(std::move(split));
            }
        }
    }

    QList<QList<qint32>> result{QList<qint32>(units, 1)};
    QList<QList<qint32>> &tail{splits[units]};
    std::ranges::sort(tail);
    std::ranges::move(
        tail | std::views::filter([units](const QList<qint32> &split) { return split.size() < units; }),
        std::back_inserter(result)
    );
    return result;
}

// Compound meters in threes (6/8), the other odd ones in twos closed by a three (7/8 = 2+2+3), the rest in units.
QList<qint32> defaultGrouping(qint32 numerator, qint32 denominator)
{
    if (denominator < 8 || numerator <= 3) {
        return QList<qint32>(numerator, 1);
    }
    if (numerator % 3 == 0) {
        return QList<qint32>(numerator / 3, 3);
    }
    if (numerator % 2 == 0) {
        return QList<qint32>(numerator, 1);
    }

    QList<qint32> groups((numerator - 3) / 2, 2);
    groups.emplace_back(3);
    return groups;
}

QString groupingName(const QList<qint32> &groups)
{
    QStringList parts;
    parts.reserve(groups.size());
    std::ranges::transform(groups, std::back_inserter(parts), [](qint32 group) { return QString::number(group); });
    return parts.join(u'+');
}

void build(const Description &description, Pattern &pattern) noexcept
{
    const bool even{uniform(description.groups)};
    const qint32 cycle{std::max(description.cycle, 1)};
    pattern.beatCount = std::clamp(static_cast<qint32>(description.groups.size()), 1, maxBeats);
    pattern.bpm = description.bpm;
    pattern.playBars = std::max(description.playBars, 1);
    pattern.muteBars = std::max(description.muteBars, 0);

    const auto pulses{[&](qint32 beat) { return even ? 1.0 : static_cast<double>(description.groups.value(beat, 1)); }};
    const double total{std::transform_reduce(
        std::views::iota(0, pattern.beatCount).begin(),
        std::views::iota(0, pattern.beatCount).end(),
        0.0,
        std::plus{},
        pulses
    )};

    qint32 end{0};
    qint32 nextPoly{0};
    double start{0.0};
    for (qint32 b{0}; b < pattern.beatCount; ++b) {
        Beat &beat{pattern.beats[b]};
        beat.pulses = pulses(b);
        beat.firstTick = end;

        const qint32 ticks{even ? cycle : description.groups.value(b, 1) * cycle};
        for (qint32 i{0}; i < ticks && end < maxTicks; ++i) {
            pattern.ticks[end] = Tick{
                .fraction = tickFraction(i, ticks, cycle, description.swing),
                .subdivision = i,
                .level = tickLevel(description, cycle, b, i),
                .main = true,
                .poly = false
            };
            ++end;
        }

        for (; nextPoly < description.polyrhythm; ++nextPoly) {
            const double position{(nextPoly * total / description.polyrhythm) - start};
            if (position >= beat.pulses - kEpsilon) {
                break;
            }
            addPolyTick(pattern, beat.firstTick, end, position / beat.pulses);
        }

        beat.tickCount = end - beat.firstTick;
        start += beat.pulses;
    }
}

} // namespace rhythm

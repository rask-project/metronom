#include "Metronome.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QDebug>
#include <QMediaDevices>
#include <QSettings>
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <numbers>
#include <numeric>
#include <ranges>
#include <type_traits>

namespace
{
struct ClickSound {
    double freq;
    double durationSeconds;
    double decaySeconds;
    double amplitude;
};

constexpr ClickSound kAccentClick{.freq = 3400.0, .durationSeconds = 0.012, .decaySeconds = 0.0025, .amplitude = 0.9};
constexpr ClickSound kBeatClick{.freq = 2200.0, .durationSeconds = 0.009, .decaySeconds = 0.002, .amplitude = 0.6};
constexpr ClickSound
    kSubdivisionClick{.freq = 1600.0, .durationSeconds = 0.006, .decaySeconds = 0.0015, .amplitude = 0.3};

constexpr ClickSound kPolyClick{.freq = 900.0, .durationSeconds = 0.014, .decaySeconds = 0.003, .amplitude = 0.7};

constexpr qint32 kMinBpm{20};
constexpr qint32 kMaxBpm{300};
constexpr qint32 kMaxNumerator{12};
constexpr std::array<qint32, 4> kDenominators{2, 4, 8, 16};
constexpr qint32 kMinSwing{50};
constexpr qint32 kMaxSwing{75};
constexpr qint32 kMaxBars{16};
constexpr qint32 kTapHistory{4};
constexpr qint32 kPositionPollMs{4};

constexpr std::array<Metronome::NoteValue, 12> kNoteValues{
    Metronome::Half,
    Metronome::DottedQuarter,
    Metronome::Quarter,
    Metronome::DottedEighth,
    Metronome::Eighth,
    Metronome::Sixteenth,
    Metronome::ThirtySecond,
    Metronome::Duplet,
    Metronome::Triplet,
    Metronome::Quartuplet,
    Metronome::Quintuplet,
    Metronome::Sextuplet
};

// Plain note lengths in 1/32 of a whole note, so dotted notes are whole numbers; 0 for tuplets.
constexpr qint32 kWholeLength{32};

constexpr qint32 noteLength(Metronome::NoteValue noteValue) noexcept
{
    switch (noteValue) {
    case Metronome::Half:
        return 16;
    case Metronome::DottedQuarter:
        return 12;
    case Metronome::Quarter:
        return 8;
    case Metronome::DottedEighth:
        return 6;
    case Metronome::Eighth:
        return 4;
    case Metronome::Sixteenth:
        return 2;
    case Metronome::ThirtySecond:
        return 1;
    default:
        return 0;
    }
}

// Tuplets split the beat itself: duplets and quartuplets a dotted (three-unit) beat, the others a plain one.
constexpr qint32 tupletCount(Metronome::NoteValue noteValue) noexcept
{
    switch (noteValue) {
    case Metronome::Duplet:
        return 2;
    case Metronome::Triplet:
        return 3;
    case Metronome::Quartuplet:
        return 4;
    case Metronome::Quintuplet:
        return 5;
    case Metronome::Sextuplet:
        return 6;
    default:
        return 0;
    }
}

constexpr bool splitsDottedBeat(Metronome::NoteValue noteValue) noexcept
{
    return noteValue == Metronome::Duplet || noteValue == Metronome::Quartuplet;
}

constexpr bool isDotted(Metronome::NoteValue noteValue) noexcept
{
    return noteValue == Metronome::DottedQuarter || noteValue == Metronome::DottedEighth;
}

constexpr rhythm::Level accentLevel(qint32 accent) noexcept
{
    switch (accent) {
    case Metronome::Strong:
        return rhythm::Level::Accent;
    case Metronome::Muted:
        return rhythm::Level::Silent;
    default:
        return rhythm::Level::Beat;
    }
}

QList<qint32> defaultAccents(qsizetype beats)
{
    QList<qint32> accents(beats, Metronome::Normal);
    accents.first() = Metronome::Strong;
    return accents;
}

constexpr quint32 kCountingInFlag{1U << 17U};
constexpr quint32 kSilentBarFlag{1U << 16U};

constexpr quint32
packTickPosition(quint32 serial, qint32 beat, qint32 subdivision, bool countingIn, bool silentBar) noexcept
{
    return ((serial & 0x3FFFU) << 18U) | (countingIn ? kCountingInFlag : 0U) | (silentBar ? kSilentBarFlag : 0U) |
           (static_cast<quint32>(beat) << 8U) | static_cast<quint32>(subdivision);
}

constexpr qint32 unpackField(quint32 packed, quint32 shift, quint32 mask) noexcept
{
    return static_cast<qint32>((packed >> shift) & mask);
}

template <typename T> T fromNormalized(float value) noexcept
{
    if constexpr (std::is_same_v<T, float>) {
        return std::clamp(value, -1.0f, 1.0f);
    }

    const qint32 clamped{std::clamp(static_cast<qint32>(std::lround(value * 32767.0f)), -32768, 32767)};
    return static_cast<qint16>(clamped);
}

QAudioFormat chooseFormat(const QAudioDevice &device)
{
    static constexpr std::array<qint32, 7> sampleRates{44100, 48000, 44000, 32000, 22050, 16000, 8000};
    static constexpr std::array<qint32, 2> channelCounts{2, 1};
    static constexpr std::array<QAudioFormat::SampleFormat, 2> sampleFormats{QAudioFormat::Int16, QAudioFormat::Float};

    for (const qint32 rate : sampleRates) {
        for (const qint32 channels : channelCounts) {
            for (const auto sampleFormat : sampleFormats) {
                QAudioFormat format;
                format.setSampleRate(rate);
                format.setChannelCount(channels);
                format.setSampleFormat(sampleFormat);

                if (device.isFormatSupported(format)) {
                    return format;
                }
            }
        }
    }

    return device.preferredFormat();
}

QList<float> renderClick(const ClickSound &sound, qint32 sampleRate)
{
    const auto samples{static_cast<qsizetype>(sampleRate * sound.durationSeconds)};
    QList<float> click(samples);
    quint32 seed{1};

    for (qsizetype i{0}; i < samples; ++i) {
        const double t{static_cast<double>(i) / sampleRate};
        const double envelope{std::exp(-t / sound.decaySeconds)};
        seed = (seed * 1664525u) + 1013904223u;
        const double noise{(static_cast<double>(seed >> 8U) / 8388608.0) - 1.0};
        const double tone{std::sin(2.0 * std::numbers::pi * sound.freq * t)};
        const double sample{(0.6 * tone) + (0.4 * noise)};
        click[i] = static_cast<float>(sample * envelope * sound.amplitude);
    }

    return click;
}
} // namespace

Metronome::Metronome(QObject *parent)
    : QObject(parent)
    , m_devices(QMediaDevices::audioOutputs())
    , m_currentDevice(defaultDeviceIndex())
{
    m_autoIncrement = QSettings().value("autoIncrement", false).toBool();
    m_autoIncrementInterval = QSettings().value("autoIncrementInterval", 60).toInt();
    m_autoIncrementTimer.setSingleShot(false);
    connect(&m_autoIncrementTimer, &QTimer::timeout, this, &Metronome::nextTempoMarking);

    m_positionTimer.setTimerType(Qt::PreciseTimer);
    m_positionTimer.setInterval(kPositionPollMs);
    connect(&m_positionTimer, &QTimer::timeout, this, &Metronome::pollPosition);
    connect(this, &Metronome::bpmChanged, this, &Metronome::updatePlaybackContent);
    connect(this, &Metronome::timeSignatureChanged, this, &Metronome::updatePlaybackContent);
    connect(this, &Metronome::noteValueChanged, this, &Metronome::updatePlaybackContent);

    publishPattern();
    rebuildAudio();
}

Metronome::~Metronome()
{
    stop();
}

qint32 Metronome::defaultDeviceIndex() const
{
    const auto it{std::ranges::find_if(m_devices, &QAudioDevice::isDefault)};
    return it == m_devices.end() ? 0 : static_cast<qint32>(std::distance(m_devices.begin(), it));
}

QAudioDevice Metronome::deviceAt(qint32 index) const
{
    if (m_devices.isEmpty()) {
        return QMediaDevices::defaultAudioOutput();
    }
    return m_devices.value(index);
}

void Metronome::rebuildAudio()
{
    const QAudioDevice device{deviceAt(m_currentDevice)};
    m_format = chooseFormat(device);
    m_sampleRate = m_format.sampleRate();
    m_channelCount = m_format.channelCount();
    m_accentClick = renderClick(kAccentClick, m_sampleRate);
    m_beatClick = renderClick(kBeatClick, m_sampleRate);
    m_subdivisionClick = renderClick(kSubdivisionClick, m_sampleRate);
    m_polyClick = renderClick(kPolyClick, m_sampleRate);
    m_sink = std::make_unique<QAudioSink>(device, m_format);
}

QList<QString> Metronome::audioDeviceNames() const
{
    QList<QString> names;
    names.reserve(m_devices.size());
    std::ranges::transform(m_devices, std::back_inserter(names), &QAudioDevice::description);
    return names;
}

qint32 Metronome::currentAudioDevice() const
{
    return m_currentDevice;
}

void Metronome::setCurrentAudioDevice(qint32 index)
{
    if (index < 0 || index >= m_devices.size()) {
        return;
    }

    if (index == m_currentDevice) {
        return;
    }

    const bool wasRunning{m_running};
    if (wasRunning) {
        stop();
    }

    m_currentDevice = index;
    rebuildAudio();

    emit currentAudioDeviceChanged();

    if (wasRunning) {
        start();
    }
}

qint32 Metronome::bpm() const
{
    return m_bpm;
}

void Metronome::setBpm(qint32 bpm)
{
    const qint32 clamped{std::clamp(bpm, kMinBpm, kMaxBpm)};
    if (clamped == m_bpm) {
        return;
    }

    m_bpm = clamped;
    publishPattern();
    emit bpmChanged();
}

qint32 Metronome::minBpm() const
{
    return kMinBpm;
}

qint32 Metronome::maxBpm() const
{
    return kMaxBpm;
}

qint32 Metronome::numerator() const
{
    return m_numerator;
}

void Metronome::setNumerator(qint32 numerator)
{
    if (numerator < 1 || numerator > kMaxNumerator || numerator == m_numerator) {
        return;
    }

    m_numerator = numerator;
    applyTimeSignature();
}

qint32 Metronome::denominator() const
{
    return m_denominator;
}

void Metronome::setDenominator(qint32 denominator)
{
    if (denominator == m_denominator || !std::ranges::contains(kDenominators, denominator)) {
        return;
    }

    m_denominator = denominator;
    applyTimeSignature();
}

QList<qint32> Metronome::numerators() const
{
    QList<qint32> values;
    std::ranges::copy(std::views::iota(1, kMaxNumerator + 1), std::back_inserter(values));
    return values;
}

QList<qint32> Metronome::denominators() const
{
    return {kDenominators.begin(), kDenominators.end()};
}

void Metronome::applyTimeSignature()
{
    emit timeSignatureChanged();
    applyGrouping(rhythm::defaultGrouping(m_numerator, m_denominator));
}

QList<QString> Metronome::groupings() const
{
    QList<QString> names;
    std::ranges::transform(rhythm::groupings(m_numerator), std::back_inserter(names), rhythm::groupingName);
    return names;
}

QString Metronome::grouping() const
{
    return rhythm::groupingName(m_groups);
}

void Metronome::setGrouping(const QString &grouping)
{
    const QList<QList<qint32>> candidates{rhythm::groupings(m_numerator)};
    const auto it{std::ranges::find(candidates, grouping, rhythm::groupingName)};
    if (it == candidates.end() || *it == m_groups) {
        return;
    }
    applyGrouping(*it);
}

void Metronome::applyGrouping(QList<qint32> groups)
{
    m_groups = std::move(groups);
    m_accents = defaultAccents(m_groups.size());

    if (cycleFor(m_noteValue) == 0) {
        const QList<qint32> available{availableNoteValues()};
        if (!available.isEmpty()) {
            m_noteValue = static_cast<NoteValue>(available.first());
            emit noteValueChanged();
        }
    }

    emit groupingChanged();
    emit accentsChanged();
    applySubdivisions();
}

qint32 Metronome::beatsPerMeasure() const
{
    return static_cast<qint32>(m_groups.size());
}

qint32 Metronome::beatPulses(qint32 beat) const
{
    return rhythm::uniform(m_groups) ? 1 : m_groups.value(beat, 1);
}

QList<qint32> Metronome::beatLengths() const
{
    QList<qint32> lengths;
    std::ranges::transform(std::views::iota(0, beatsPerMeasure()), std::back_inserter(lengths), [this](qint32 beat) {
        return beatPulses(beat);
    });
    return lengths;
}

bool Metronome::beatPattern() const
{
    return rhythm::uniform(m_groups);
}

QList<qint32> Metronome::accents() const
{
    return m_accents;
}

void Metronome::setAccents(const QList<qint32> &accents)
{
    const bool valid{std::ranges::all_of(accents, [](qint32 accent) { return accent >= Muted && accent <= Strong; })};
    if (!valid || accents.size() != m_groups.size() || accents == m_accents) {
        return;
    }

    m_accents = accents;
    publishPattern();
    emit accentsChanged();
}

void Metronome::cycleAccent(qint32 beat)
{
    if (beat < 0 || beat >= m_accents.size()) {
        return;
    }

    // Strong → Normal → Muted → Strong.
    m_accents[beat] = (m_accents.at(beat) + Strong) % (Strong + 1);
    publishPattern();
    emit accentsChanged();
}

// Ticks per beat when the groups are equal, per unit otherwise; 0 when the note value does not fit the meter.
qint32 Metronome::cycleFor(NoteValue noteValue) const
{
    const bool even{rhythm::uniform(m_groups)};
    const qint32 group{m_groups.first()};

    if (const qint32 count{tupletCount(noteValue)}; count > 0) {
        return even && (group == 3) == splitsDottedBeat(noteValue) ? count : 0;
    }

    const qint32 unit{kWholeLength / m_denominator};
    const qint32 span{even ? unit * group : unit};
    const qint32 length{noteLength(noteValue)};
    if (length == 0 || span % length != 0) {
        return 0;
    }

    const qint32 ticks{span / length};
    if (isDotted(noteValue) && ticks != 1) {
        return 0;
    }

    const qint32 beatTicks{even ? ticks : ticks * std::ranges::max(m_groups)};
    return beatTicks <= rhythm::maxSubdivisions ? ticks : 0;
}

qint32 Metronome::cycle() const
{
    return cycleFor(m_noteValue);
}

Metronome::NoteValue Metronome::noteValue() const
{
    return m_noteValue;
}

void Metronome::setNoteValue(NoteValue noteValue)
{
    if (noteValue == m_noteValue || cycleFor(noteValue) == 0) {
        return;
    }

    m_noteValue = noteValue;
    emit noteValueChanged();
    applySubdivisions();
}

void Metronome::applySubdivisions()
{
    if (m_subdivisionPattern.size() != cycle()) {
        m_subdivisionPattern = QList<bool>(cycle(), true);
    }

    emit subdivisionsChanged();
    publishPattern();
}

// From the fewest ticks per beat to the most.
QList<qint32> Metronome::availableNoteValues() const
{
    QList<NoteValue> fitting;
    std::ranges::copy_if(kNoteValues, std::back_inserter(fitting), [this](NoteValue value) {
        return cycleFor(value) > 0;
    });
    std::ranges::stable_sort(fitting, {}, [this](NoteValue value) { return cycleFor(value); });

    QList<qint32> values;
    std::ranges::transform(fitting, std::back_inserter(values), [](NoteValue value) {
        return static_cast<qint32>(value);
    });
    return values;
}

QList<qint32> Metronome::beatSubdivisions() const
{
    QList<qint32> ticks;
    std::ranges::transform(m_groups, std::back_inserter(ticks), [this](qint32 group) {
        return rhythm::uniform(m_groups) ? cycle() : group * cycle();
    });
    return ticks;
}

QList<bool> Metronome::subdivisionPattern() const
{
    return m_subdivisionPattern;
}

void Metronome::setSubdivisionPattern(const QList<bool> &pattern)
{
    if (pattern.size() != m_subdivisionPattern.size() || pattern == m_subdivisionPattern) {
        return;
    }

    m_subdivisionPattern = pattern;
    emit subdivisionsChanged();
    publishPattern();
}

void Metronome::toggleSubdivision(qint32 index)
{
    if (index < 0 || index >= m_subdivisionPattern.size()) {
        return;
    }

    m_subdivisionPattern[index] = !m_subdivisionPattern.at(index);
    emit subdivisionsChanged();
    publishPattern();
}

bool Metronome::swingAvailable() const
{
    return tupletCount(m_noteValue) == 0 && cycle() % 2 == 0;
}

qint32 Metronome::swing() const
{
    return m_swing;
}

void Metronome::setSwing(qint32 swing)
{
    const qint32 clamped{std::clamp(swing, kMinSwing, kMaxSwing)};
    if (clamped == m_swing) {
        return;
    }

    m_swing = clamped;
    publishPattern();
    emit swingChanged();
}

qint32 Metronome::polyrhythm() const
{
    return m_polyrhythm;
}

void Metronome::setPolyrhythm(qint32 polyrhythm)
{
    const qint32 clamped{std::clamp(polyrhythm, 0, rhythm::maxPolyrhythm)};
    if (clamped == m_polyrhythm) {
        return;
    }

    m_polyrhythm = clamped;
    publishPattern();
    emit polyrhythmChanged();
}

qint32 Metronome::maxPolyrhythm() const
{
    return rhythm::maxPolyrhythm;
}

bool Metronome::countIn() const
{
    return m_countIn;
}

void Metronome::setCountIn(bool enabled)
{
    if (enabled == m_countIn) {
        return;
    }

    m_countIn = enabled;
    emit practiceChanged();
}

bool Metronome::gapTrainer() const
{
    return m_gapTrainer;
}

void Metronome::setGapTrainer(bool enabled)
{
    if (enabled == m_gapTrainer) {
        return;
    }

    m_gapTrainer = enabled;
    publishPattern();
    emit practiceChanged();
}

qint32 Metronome::playBars() const
{
    return m_playBars;
}

void Metronome::setPlayBars(qint32 bars)
{
    const qint32 clamped{std::clamp(bars, 1, kMaxBars)};
    if (clamped == m_playBars) {
        return;
    }

    m_playBars = clamped;
    publishPattern();
    emit practiceChanged();
}

qint32 Metronome::muteBars() const
{
    return m_muteBars;
}

void Metronome::setMuteBars(qint32 bars)
{
    const qint32 clamped{std::clamp(bars, 1, kMaxBars)};
    if (clamped == m_muteBars) {
        return;
    }

    m_muteBars = clamped;
    publishPattern();
    emit practiceChanged();
}

qint32 Metronome::maxBars() const
{
    return kMaxBars;
}

void Metronome::tap()
{
    const qint64 timeoutMs{60000 / kMinBpm};
    if (!m_tapTimer.isValid() || m_tapTimer.elapsed() > timeoutMs) {
        m_tapIntervals.clear();
        m_tapTimer.start();
        return;
    }

    m_tapIntervals.emplace_back(m_tapTimer.restart());
    if (m_tapIntervals.size() > kTapHistory) {
        m_tapIntervals.removeFirst();
    }

    const qint64 total{std::reduce(m_tapIntervals.begin(), m_tapIntervals.end(), qint64{0})};
    if (total > 0) {
        setBpm(qRound(60000.0 * static_cast<double>(m_tapIntervals.size()) / static_cast<double>(total)));
    }
}

bool Metronome::running() const
{
    return m_running;
}

qint32 Metronome::currentBeat() const
{
    return m_currentBeat;
}

qint32 Metronome::currentSubdivision() const
{
    return m_currentSubdivision;
}

bool Metronome::countingIn() const
{
    return m_countingIn;
}

bool Metronome::silentBar() const
{
    return m_silentBar;
}

qint32 Metronome::beatInterval() const
{
    return m_beatInterval;
}

void Metronome::publishPattern()
{
    rhythm::Description description{
        .groups = m_groups,
        .levels = {},
        .pattern = m_subdivisionPattern,
        .bpm = static_cast<double>(m_bpm),
        .cycle = cycle(),
        .swing = swingAvailable() ? m_swing : kMinSwing,
        .polyrhythm = m_polyrhythm,
        .playBars = m_playBars,
        .muteBars = m_gapTrainer ? m_muteBars : 0
    };
    std::ranges::transform(m_accents, std::back_inserter(description.levels), accentLevel);

    rhythm::build(description, m_pattern.back());
    m_pattern.publish();
}

void Metronome::pollPosition()
{
    const quint32 position{m_tickPosition.load()};
    if (position == m_lastTickPosition) {
        return;
    }

    m_lastTickPosition = position;
    m_currentBeat = unpackField(position, 8U, 0xFFU);
    m_currentSubdivision = unpackField(position, 0U, 0xFFU);
    m_countingIn = (position & kCountingInFlag) != 0U;
    m_silentBar = (position & kSilentBarFlag) != 0U;
    m_beatInterval = qRound(60000.0 * beatPulses(m_currentBeat) / m_bpm);
    emit ticked();
}

float Metronome::Voice::next() noexcept
{
    if (click == nullptr) {
        return 0.0f;
    }

    const float value{(*click)[position]};
    ++position;
    if (position >= click->size()) {
        click = nullptr;
    }
    return value;
}

template <typename T> void Metronome::mixVoices(QSpan<T> samples, qsizetype from, qsizetype to) noexcept
{
    for (qsizetype frame{from}; frame < to && (m_mainVoice.active() || m_polyVoice.active()); ++frame) {
        const T value{fromNormalized<T>(m_mainVoice.next() + m_polyVoice.next())};
        std::ranges::fill(samples.subspan(frame * m_channelCount, m_channelCount), value);
    }
}

template <typename T> void Metronome::fillSamples(QSpan<T> samples) noexcept
{
    std::ranges::fill(samples, fromNormalized<T>(0.0f));

    const qsizetype frameCount{samples.size() / m_channelCount};
    qsizetype frame{0};

    while (frame < frameCount) {
        const qint64 tickFrame{static_cast<qint64>(m_nextTickFrame) - m_framesWritten};
        const auto end{static_cast<qsizetype>(std::clamp<qint64>(tickFrame, frame, frameCount))};
        mixVoices(samples, frame, end);
        frame = end;

        if (frame < frameCount) {
            startTick();
        }
    }

    m_framesWritten += frameCount;
}

// The measure is latched at each beat, so a change never breaks the beat grid.
void Metronome::startBeat() noexcept
{
    m_pattern.consume();
    const rhythm::Pattern &pattern{m_pattern.front()};
    if (m_audioBeat >= pattern.beatCount) {
        m_audioBeat = 0;
    }

    m_beatFrames = 60.0 * m_sampleRate * pattern.beats[m_audioBeat].pulses / pattern.bpm;
    m_beatStartFrame = m_nextTickFrame;
}

void Metronome::startTick() noexcept
{
    if (m_audioTick == 0) {
        startBeat();
    }

    const rhythm::Pattern &pattern{m_pattern.front()};
    const rhythm::Beat &beat{pattern.beats[m_audioBeat]};
    playTick(pattern, pattern.ticks[beat.firstTick + m_audioTick]);

    ++m_audioTick;
    if (m_audioTick < beat.tickCount) {
        m_nextTickFrame = m_beatStartFrame + (m_beatFrames * pattern.ticks[beat.firstTick + m_audioTick].fraction);
        return;
    }

    m_audioTick = 0;
    m_nextTickFrame = m_beatStartFrame + m_beatFrames;
    ++m_audioBeat;
    if (m_audioBeat >= pattern.beatCount) {
        m_audioBeat = 0;
        ++m_audioBar;
    }
}

// A count-in bar plays the beats alone; gap-trainer bars play nothing but still report the position.
void Metronome::playTick(const rhythm::Pattern &pattern, const rhythm::Tick &tick) noexcept
{
    const bool countingIn{m_audioBar < 0};
    const qint32 barCycle{pattern.playBars + pattern.muteBars};
    const bool silentBar{!countingIn && pattern.muteBars > 0 && m_audioBar % barCycle >= pattern.playBars};

    if (tick.main) {
        ++m_tickSerial;
        m_tickPosition.store(packTickPosition(m_tickSerial, m_audioBeat, tick.subdivision, countingIn, silentBar));
    }

    if (silentBar) {
        return;
    }

    if (countingIn) {
        if (tick.main && tick.subdivision == 0) {
            m_mainVoice.start(m_audioBeat == 0 ? &m_accentClick : &m_beatClick);
        }
        return;
    }

    if (const QList<float> *click{clickFor(tick.level)}; click != nullptr) {
        m_mainVoice.start(click);
    }
    if (tick.poly) {
        m_polyVoice.start(&m_polyClick);
    }
}

const QList<float> *Metronome::clickFor(rhythm::Level level) const noexcept
{
    switch (level) {
    case rhythm::Level::Accent:
        return &m_accentClick;
    case rhythm::Level::Beat:
        return &m_beatClick;
    case rhythm::Level::Subdivision:
        return &m_subdivisionClick;
    case rhythm::Level::Silent:
        break;
    }
    return nullptr;
}

void Metronome::start()
{
    if (m_running) {
        return;
    }

    if (m_format.sampleFormat() != QAudioFormat::Int16 && m_format.sampleFormat() != QAudioFormat::Float) {
        qWarning() << "Unsupported audio sample format";
        return;
    }

    m_mainVoice = {};
    m_polyVoice = {};
    m_nextTickFrame = 0.0;
    m_framesWritten = 0;
    m_audioBar = m_countIn ? -1 : 0;
    m_audioBeat = 0;
    m_audioTick = 0;
    m_tickSerial = 0;
    m_tickPosition.store(0);
    m_lastTickPosition = 0;
    m_currentBeat = 0;
    m_currentSubdivision = 0;
    m_countingIn = m_countIn;
    m_silentBar = false;

    m_running = true;
    m_screenLock.emplace(QStringLiteral("Metronome is playing"));
    updatePlaybackContent();
    m_playbackService.setPlaying(true);

    if (m_format.sampleFormat() == QAudioFormat::Int16) {
        m_sink->start([this](QSpan<qint16> samples) { fillSamples(samples); });
    } else {
        m_sink->start([this](QSpan<float> samples) { fillSamples(samples); });
    }

    m_positionTimer.start();
    emit runningChanged();
    updateAutoIncrementTimer();
}

void Metronome::toggle()
{
    if (m_running) {
        stop();
        return;
    }
    start();
}

void Metronome::stop()
{
    if (!m_running) {
        return;
    }

    m_running = false;
    m_screenLock.reset();
    m_playbackService.setPlaying(false);

    m_sink->stop();
    m_positionTimer.stop();
    emit runningChanged();
    updateAutoIncrementTimer();
}

void Metronome::updatePlaybackContent()
{
    m_playbackService.setContent(
        QStringLiteral("%1 BPM · %2/%3").arg(m_bpm).arg(m_numerator).arg(m_denominator),
        static_cast<qint32>(m_noteValue),
        tr("Resume"),
        tr("Stop")
    );
}

void Metronome::increaseBpm()
{
    setBpm(m_bpm + 1);
}

void Metronome::decreaseBpm()
{
    setBpm(m_bpm - 1);
}

QList<qint32> Metronome::tempoMarkings() const
{
    return QList<qint32>(std::begin(tempoMarkingsValues), std::end(tempoMarkingsValues));
}

void Metronome::nextTempoMarking()
{
    const auto it{std::ranges::upper_bound(tempoMarkingsValues, m_bpm)};
    if (it != std::ranges::end(tempoMarkingsValues)) {
        setBpm(*it);
    }
}

void Metronome::previousTempoMarking()
{
    const auto it{std::ranges::lower_bound(tempoMarkingsValues, m_bpm)};
    if (it != std::ranges::begin(tempoMarkingsValues)) {
        setBpm(*std::prev(it));
    }
}

bool Metronome::autoIncrement() const
{
    return m_autoIncrement;
}

void Metronome::setAutoIncrement(bool enabled)
{
    if (m_autoIncrement == enabled) {
        return;
    }

    m_autoIncrement = enabled;
    QSettings().setValue("autoIncrement", enabled);
    emit autoIncrementChanged();
    updateAutoIncrementTimer();
}

qint32 Metronome::autoIncrementInterval() const
{
    return m_autoIncrementInterval;
}

void Metronome::setAutoIncrementInterval(qint32 seconds)
{
    if (m_autoIncrementInterval == seconds) {
        return;
    }

    m_autoIncrementInterval = seconds;
    QSettings().setValue("autoIncrementInterval", seconds);
    emit autoIncrementIntervalChanged();
    updateAutoIncrementTimer();
}

void Metronome::updateAutoIncrementTimer()
{
    if (m_running && m_autoIncrement) {
        m_autoIncrementTimer.start(m_autoIncrementInterval * 1000);
    } else {
        m_autoIncrementTimer.stop();
    }
}

QString Metronome::tempoMarking() const
{
    static_assert(std::size(tempoMarkingsValues) == tempoMarkingNames.size());

    const auto begin{std::ranges::begin(tempoMarkingsValues)};
    const auto it{std::ranges::upper_bound(tempoMarkingsValues, m_bpm)};
    const qint32 index{(it == begin) ? 0 : static_cast<qint32>(it - begin) - 1};
    return QString::fromUtf8(tempoMarkingNames[index]);
}

#pragma once

#include "PlaybackService.h"
#include "Rhythm.h"

#include <Rask/Platform/ScreenLockInhibitor.h>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QSpan>
#include <QString>
#include <QTimer>
#include <QtQmlIntegration/qqmlintegration.h>
#include <array>
#include <atomic>
#include <memory>
#include <optional>

class QAudioSink;

class Metronome : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(qint32 bpm READ bpm WRITE setBpm NOTIFY bpmChanged)
    Q_PROPERTY(qint32 minBpm READ minBpm CONSTANT)
    Q_PROPERTY(qint32 maxBpm READ maxBpm CONSTANT)
    Q_PROPERTY(qint32 numerator READ numerator WRITE setNumerator NOTIFY timeSignatureChanged)
    Q_PROPERTY(qint32 denominator READ denominator WRITE setDenominator NOTIFY timeSignatureChanged)
    Q_PROPERTY(QList<qint32> numerators READ numerators CONSTANT)
    Q_PROPERTY(QList<qint32> denominators READ denominators CONSTANT)
    Q_PROPERTY(QList<QString> groupings READ groupings NOTIFY timeSignatureChanged)
    Q_PROPERTY(QString grouping READ grouping WRITE setGrouping NOTIFY groupingChanged)
    Q_PROPERTY(qint32 beatsPerMeasure READ beatsPerMeasure NOTIFY groupingChanged)
    Q_PROPERTY(QList<qint32> beatLengths READ beatLengths NOTIFY groupingChanged)
    Q_PROPERTY(bool beatPattern READ beatPattern NOTIFY groupingChanged)
    Q_PROPERTY(QList<qint32> accents READ accents WRITE setAccents NOTIFY accentsChanged)
    Q_PROPERTY(NoteValue noteValue READ noteValue WRITE setNoteValue NOTIFY noteValueChanged)
    Q_PROPERTY(QList<qint32> availableNoteValues READ availableNoteValues NOTIFY groupingChanged)
    Q_PROPERTY(QList<qint32> beatSubdivisions READ beatSubdivisions NOTIFY subdivisionsChanged)
    Q_PROPERTY(QList<bool> subdivisionPattern READ subdivisionPattern WRITE setSubdivisionPattern NOTIFY
                   subdivisionsChanged)
    Q_PROPERTY(bool swingAvailable READ swingAvailable NOTIFY subdivisionsChanged)
    Q_PROPERTY(qint32 swing READ swing WRITE setSwing NOTIFY swingChanged)
    Q_PROPERTY(qint32 polyrhythm READ polyrhythm WRITE setPolyrhythm NOTIFY polyrhythmChanged)
    Q_PROPERTY(qint32 maxPolyrhythm READ maxPolyrhythm CONSTANT)
    Q_PROPERTY(bool countIn READ countIn WRITE setCountIn NOTIFY practiceChanged)
    Q_PROPERTY(bool gapTrainer READ gapTrainer WRITE setGapTrainer NOTIFY practiceChanged)
    Q_PROPERTY(qint32 playBars READ playBars WRITE setPlayBars NOTIFY practiceChanged)
    Q_PROPERTY(qint32 muteBars READ muteBars WRITE setMuteBars NOTIFY practiceChanged)
    Q_PROPERTY(qint32 maxBars READ maxBars CONSTANT)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(qint32 currentBeat READ currentBeat NOTIFY ticked)
    Q_PROPERTY(qint32 currentSubdivision READ currentSubdivision NOTIFY ticked)
    Q_PROPERTY(bool countingIn READ countingIn NOTIFY ticked)
    Q_PROPERTY(bool silentBar READ silentBar NOTIFY ticked)
    Q_PROPERTY(qint32 beatInterval READ beatInterval NOTIFY ticked)
    Q_PROPERTY(QList<qint32> tempoMarkings READ tempoMarkings CONSTANT)
    Q_PROPERTY(QString tempoMarking READ tempoMarking NOTIFY bpmChanged)
    Q_PROPERTY(QList<QString> audioDeviceNames READ audioDeviceNames CONSTANT)
    Q_PROPERTY(qint32 currentAudioDevice READ currentAudioDevice WRITE setCurrentAudioDevice NOTIFY
                   currentAudioDeviceChanged)
    Q_PROPERTY(bool autoIncrement READ autoIncrement WRITE setAutoIncrement NOTIFY autoIncrementChanged)
    Q_PROPERTY(qint32 autoIncrementInterval READ autoIncrementInterval WRITE setAutoIncrementInterval NOTIFY
                   autoIncrementIntervalChanged)

public:
    // Values are persisted in the settings: append new ones, never reorder.
    enum NoteValue : quint8 {
        Quarter = 0,
        Eighth,
        Sixteenth,
        ThirtySecond,
        Half,
        DottedQuarter,
        DottedEighth,
        Triplet,
        Quintuplet,
        Sextuplet,
        Duplet,
        Quartuplet
    };
    Q_ENUM(NoteValue)

    enum Accent : quint8 {
        Muted = 0,
        Normal,
        Strong
    };
    Q_ENUM(Accent)

    explicit Metronome(QObject *parent = nullptr);
    ~Metronome() override;

    qint32 bpm() const;
    void setBpm(qint32 bpm);
    qint32 minBpm() const;
    qint32 maxBpm() const;

    qint32 numerator() const;
    void setNumerator(qint32 numerator);
    qint32 denominator() const;
    void setDenominator(qint32 denominator);
    QList<qint32> numerators() const;
    QList<qint32> denominators() const;

    QList<QString> groupings() const;
    QString grouping() const;
    void setGrouping(const QString &grouping);
    qint32 beatsPerMeasure() const;
    QList<qint32> beatLengths() const;
    bool beatPattern() const;
    QList<qint32> accents() const;
    void setAccents(const QList<qint32> &accents);

    NoteValue noteValue() const;
    void setNoteValue(NoteValue noteValue);
    QList<qint32> availableNoteValues() const;
    QList<qint32> beatSubdivisions() const;
    QList<bool> subdivisionPattern() const;
    void setSubdivisionPattern(const QList<bool> &pattern);
    bool swingAvailable() const;
    qint32 swing() const;
    void setSwing(qint32 swing);
    qint32 polyrhythm() const;
    void setPolyrhythm(qint32 polyrhythm);
    qint32 maxPolyrhythm() const;

    bool countIn() const;
    void setCountIn(bool enabled);
    bool gapTrainer() const;
    void setGapTrainer(bool enabled);
    qint32 playBars() const;
    void setPlayBars(qint32 bars);
    qint32 muteBars() const;
    void setMuteBars(qint32 bars);
    qint32 maxBars() const;

    bool running() const;
    qint32 currentBeat() const;
    qint32 currentSubdivision() const;
    bool countingIn() const;
    bool silentBar() const;
    qint32 beatInterval() const;
    QList<qint32> tempoMarkings() const;
    QString tempoMarking() const;

    QList<QString> audioDeviceNames() const;
    qint32 currentAudioDevice() const;
    void setCurrentAudioDevice(qint32 index);

    bool autoIncrement() const;
    void setAutoIncrement(bool enabled);
    qint32 autoIncrementInterval() const;
    void setAutoIncrementInterval(qint32 seconds);

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void increaseBpm();
    Q_INVOKABLE void decreaseBpm();
    Q_INVOKABLE void nextTempoMarking();
    Q_INVOKABLE void previousTempoMarking();
    Q_INVOKABLE void cycleAccent(qint32 beat);
    Q_INVOKABLE void toggleSubdivision(qint32 index);
    Q_INVOKABLE void tap();

signals:
    void bpmChanged();
    void timeSignatureChanged();
    void groupingChanged();
    void accentsChanged();
    void noteValueChanged();
    void subdivisionsChanged();
    void swingChanged();
    void polyrhythmChanged();
    void practiceChanged();
    void runningChanged();
    void ticked();
    void currentAudioDeviceChanged();
    void autoIncrementChanged();
    void autoIncrementIntervalChanged();

private:
    // A pre-rendered click being played.
    struct Voice {
        const QList<float> *click{nullptr};
        qsizetype position{0};

        bool active() const noexcept { return click != nullptr; }
        void start(const QList<float> *sound) noexcept
        {
            click = sound;
            position = 0;
        }
        float next() noexcept;
    };

    qint32 cycleFor(NoteValue noteValue) const;
    qint32 cycle() const;
    qint32 beatPulses(qint32 beat) const;
    void applyTimeSignature();
    void applyGrouping(QList<qint32> groups);
    void applySubdivisions();
    void publishPattern();
    void pollPosition();

    template <typename T> void fillSamples(QSpan<T> samples) noexcept;
    template <typename T> void mixVoices(QSpan<T> samples, qsizetype from, qsizetype to) noexcept;
    void startTick() noexcept;
    void startBeat() noexcept;
    void playTick(const rhythm::Pattern &pattern, const rhythm::Tick &tick) noexcept;
    const QList<float> *clickFor(rhythm::Level level) const noexcept;

    QAudioDevice deviceAt(qint32 index) const;
    qint32 defaultDeviceIndex() const;
    void rebuildAudio();
    void updateAutoIncrementTimer();
    void updatePlaybackContent();

    static constexpr qint32 sampleRate{44100};
    static constexpr std::array<qint32, 10> tempoMarkingsValues{20, 40, 60, 66, 76, 108, 120, 168, 184, 208};
    static constexpr std::array<const char *, 10> tempoMarkingNames{
        "Grave",
        "Largo",
        "Larghetto",
        "Adagio",
        "Andante",
        "Moderato",
        "Allegro",
        "Vivace",
        "Presto",
        "Prestissimo"
    };

    // Audio thread: playing clicks and scheduler state.
    Voice m_mainVoice;
    Voice m_polyVoice;
    double m_nextTickFrame{0.0};
    double m_beatStartFrame{0.0};
    double m_beatFrames{0.0};
    qint64 m_framesWritten{0};

    std::unique_ptr<QAudioSink> m_sink;
    QList<QAudioDevice> m_devices;
    QAudioFormat m_format;
    QList<float> m_accentClick;
    QList<float> m_beatClick;
    QList<float> m_subdivisionClick;
    QList<float> m_polyClick;
    QList<qint32> m_groups{1, 1, 1, 1};
    QList<qint32> m_accents{Strong, Normal, Normal, Normal};
    QList<bool> m_subdivisionPattern{true};
    QList<qint64> m_tapIntervals;
    PlaybackService m_playbackService{[this] { start(); }, [this] { stop(); }};
    std::optional<rask::ScreenLockInhibitor> m_screenLock;
    QTimer m_autoIncrementTimer;
    QTimer m_positionTimer;
    QElapsedTimer m_tapTimer;

    // Shared between threads: the measure for the audio thread and the last tick it played.
    rhythm::TripleBuffer<rhythm::Pattern> m_pattern;
    std::atomic<quint32> m_tickPosition{0};
    quint32 m_lastTickPosition{0};
    quint32 m_tickSerial{0};

    qint32 m_audioBar{0};
    qint32 m_audioBeat{0};
    qint32 m_audioTick{0};

    qint32 m_currentDevice{0};
    qint32 m_sampleRate{sampleRate};
    qint32 m_channelCount{2};
    qint32 m_bpm{120};
    qint32 m_numerator{4};
    qint32 m_denominator{4};
    qint32 m_currentBeat{0};
    qint32 m_currentSubdivision{0};
    qint32 m_beatInterval{500};
    qint32 m_autoIncrementInterval{60};
    qint32 m_swing{50};
    qint32 m_polyrhythm{0};
    qint32 m_playBars{3};
    qint32 m_muteBars{1};
    NoteValue m_noteValue{Quarter};
    bool m_running{false};
    bool m_autoIncrement{false};
    bool m_countIn{false};
    bool m_gapTrainer{false};
    bool m_countingIn{false};
    bool m_silentBar{false};
};

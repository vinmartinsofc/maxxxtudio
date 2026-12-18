#include "RollModel.h"
#include <algorithm>
#include <cmath>
#include <limits>

RollModel::RollModel() { rebuildRows(); }

void RollModel::setClip (roll::Clip* c)
{
    clipPtr = (c != nullptr) ? c : &dummyClip;
    selection.clear();
    clearSelectionTimeRange();
    history.clear();
    insertBeat = 0.0;
    rebuildRows();
    sendChangeMessage();
}

void RollModel::rebuildRows()
{
    const bool folding = fold || foldScale;
    std::vector<bool> show (128, ! folding);

    if (foldScale)
    {
        for (int p = 0; p < 128; ++p)
            show[static_cast<size_t> (p)] = scale.contains (p);
    }
    else if (fold)
    {
        for (const auto& n : clip().notes())
            show[static_cast<size_t> (n.pitch)] = true;
        if (std::none_of (show.begin(), show.end(), [] (bool b) { return b; }))
            std::fill (show.begin(), show.end(), true);
    }

    rowPitches.clear();
    for (int p = 127; p >= 0; --p)
        if (show[static_cast<size_t> (p)])
            rowPitches.push_back (p);
}

int RollModel::pitchToRow (int pitch) const
{
    auto it = std::find (rowPitches.begin(), rowPitches.end(), pitch);
    return it == rowPitches.end() ? -1 : static_cast<int> (it - rowPitches.begin());
}

int RollModel::rowToPitch (int row) const
{
    if (row < 0 || row >= static_cast<int> (rowPitches.size())) return -1;
    return rowPitches[static_cast<size_t> (row)];
}

juce::String RollModel::gridLabel() const
{
    const double denom = 4.0 / baseGrid;            // 0.25 beat -> 1/16
    juce::String text = denom < 1.0 ? juce::String ("1 bar+") : "1/" + juce::String (static_cast<int> (std::lround (denom)));
    if (triplet) text += "T";
    if (! snap)  text += " (snap off)";
    return text;
}

void RollModel::beginEdit()
{
    history.record (clip().notes());
    if (onEditStarted)
        onEditStarted();
}

void RollModel::endEdit()
{
    if (onEditFinished)
        onEditFinished();
}

void RollModel::notify (bool rebuildRowLayout)
{
    if (rebuildRowLayout) rebuildRows();
    if (onNotesChanged) onNotesChanged();
    sendChangeMessage();
}

void RollModel::pruneSelection()
{
    for (auto it = selection.begin(); it != selection.end();)
        it = (clip().find (*it) == nullptr) ? selection.erase (it) : std::next (it);
}

void RollModel::undo()
{
    auto current = clip().notes();
    if (history.undo (current)) { clip().setNotes (std::move (current)); pruneSelection(); notify (true); }
}

void RollModel::redo()
{
    auto current = clip().notes();
    if (history.redo (current)) { clip().setNotes (std::move (current)); pruneSelection(); notify (true); }
}

void RollModel::selectAll()
{
    clearSelectionTimeRange();
    selection.clear();
    for (const auto& n : clip().notes()) selection.insert (n.id);
    sendChangeMessage();
}

void RollModel::selectNotesAtPitch (int pitch, bool additive)
{
    clearSelectionTimeRange();
    if (! additive)
        selection.clear();

    for (const auto& note : clip().notes())
        if (note.pitch == pitch)
            selection.insert (note.id);

    sendChangeMessage();
}

void RollModel::setSelectionTimeRange (double startBeat, double endBeat)
{
    const double start = std::clamp (std::min (startBeat, endBeat), 0.0, clip().length());
    const double end = std::clamp (std::max (startBeat, endBeat), 0.0, clip().length());
    if (end - start <= 1.0e-9)
        clearSelectionTimeRange();
    else
        selectionTimeRange = std::make_pair (start, end);
}

std::optional<double> RollModel::firstSelectedNoteStartBeat() const
{
    std::optional<double> earliest;
    for (const int id : selection)
        if (const auto* note = clip().find (id);
            note != nullptr && (! earliest.has_value() || note->startBeats < *earliest))
            earliest = note->startBeats;
    return earliest;
}

void RollModel::deleteSelected()
{
    if (selection.empty()) return;
    clearSelectionTimeRange();
    beginEdit();
    for (int id : selection) clip().removeNote (id);
    selection.clear();
    notify (true);
    endEdit();
}

void RollModel::duplicateSelected()
{
    if (selection.empty()) return;

    double minStart = std::numeric_limits<double>::max();
    double maxEnd   = std::numeric_limits<double>::lowest();
    for (int id : selection)
        if (auto* n = clip().find (id)) { minStart = std::min (minStart, n->startBeats); maxEnd = std::max (maxEnd, n->endBeats()); }

    const auto sourceTimeRange = selectionTimeRange;
    const bool validEnclosingRange = sourceTimeRange.has_value()
        && sourceTimeRange->first <= minStart + 1.0e-9
        && sourceTimeRange->second >= maxEnd - 1.0e-9
        && (sourceTimeRange->second - sourceTimeRange->first) >= (maxEnd - minStart) - 1.0e-9;
    const double shift = validEnclosingRange
        ? sourceTimeRange->second - sourceTimeRange->first
        : std::max (gridBeats, std::ceil ((maxEnd - minStart) / gridBeats - 1.0e-9) * gridBeats);

    beginEdit();
    std::set<int> newSelection;
    const auto sources = std::vector<int> (selection.begin(), selection.end());
    for (int id : sources)
        if (auto* n = clip().find (id))
        {
            roll::Note copy = *n;
            copy.startBeats += shift;
            newSelection.insert (clip().addNote (copy));
        }

    double newEnd = sourceTimeRange.has_value()
        ? sourceTimeRange->second + shift : 0.0;
    for (int id : newSelection) if (auto* n = clip().find (id)) newEnd = std::max (newEnd, n->endBeats());
    extendToFit (newEnd);

    selection = newSelection;
    resolveOverlaps (selection);
    if (validEnclosingRange)
        setSelectionTimeRange (sourceTimeRange->second, sourceTimeRange->second + shift);
    else
        clearSelectionTimeRange();
    notify (true);
    endEdit();
}

void RollModel::nudgeSelected (double dBeats, int dPitch)
{
    if (selection.empty()) return;

    for (int id : selection)
        if (auto* n = clip().find (id))
        {
            if (n->startBeats + dBeats < 0.0) return;
            if (n->pitch + dPitch < 0 || n->pitch + dPitch > 127) return;
        }

    beginEdit();
    for (int id : selection)
        if (auto* n = clip().find (id)) { n->startBeats += dBeats; n->pitch += dPitch; }
    notify (true);
    endEdit();
}

void RollModel::nudgeSelectedRows (int dRow)
{
    if (selection.empty() || dRow == 0) return;
    if (! foldScale)
    {
        nudgeSelected (0.0, -dRow);
        return;
    }

    const int pitchDir = dRow < 0 ? 1 : -1;
    const int steps = std::abs (dRow);
    std::vector<std::pair<int, int>> nextPitches;
    nextPitches.reserve (selection.size());
    for (int id : selection)
    {
        const auto* n = clip().find (id);
        if (n == nullptr) continue;
        int p = n->pitch;
        for (int s = 0; s < steps; ++s)
        {
            int candidate = p + pitchDir;
            while (candidate >= 0 && candidate <= 127 && ! scale.contains (candidate))
                candidate += pitchDir;
            if (candidate < 0 || candidate > 127)
                return;
            p = candidate;
        }
        nextPitches.emplace_back (id, p);
    }

    beginEdit();
    for (const auto& [id, p] : nextPitches)
        if (auto* n = clip().find (id)) n->pitch = p;
    notify (true);
    endEdit();
}

void RollModel::quantizeSelected()
{
    if (selection.empty()) return;
    beginEdit();
    for (int id : selection)
        if (auto* n = clip().find (id)) n->startBeats = std::max (0.0, roll::snapToGrid (n->startBeats, gridBeats));
    notify (false);
    endEdit();
}

void RollModel::toggleMuteSelected()
{
    if (selection.empty()) return;
    bool anyActive = false;
    for (int id : selection) if (auto* n = clip().find (id)) anyActive |= ! n->muted;

    beginEdit();
    for (int id : selection) if (auto* n = clip().find (id)) n->muted = anyActive;
    notify (false);
    endEdit();
}

void RollModel::updateGrid()     { gridBeats = baseGrid * (triplet ? 2.0 / 3.0 : 1.0); }
void RollModel::narrowGrid()     { baseGrid = std::max (1.0 / 16.0, baseGrid * 0.5); updateGrid(); sendChangeMessage(); }
void RollModel::widenGrid()      { baseGrid = std::min (4.0, baseGrid * 2.0);        updateGrid(); sendChangeMessage(); }
void RollModel::setGrid (double beats, bool useTriplet)
{
    baseGrid = std::clamp (beats, 1.0 / 16.0, 4.0);
    triplet = useTriplet;
    updateGrid();
    sendChangeMessage();
}
void RollModel::toggleSnap()     { snap = ! snap;                                    sendChangeMessage(); }
void RollModel::toggleTriplet()  { triplet = ! triplet;                              updateGrid(); sendChangeMessage(); }

void RollModel::extendToFit (double endBeat)
{
    if (endBeat > clip().length())
    {
        clip().setLength (std::ceil (endBeat / 4.0) * 4.0);
        if (onLengthChanged) onLengthChanged();
    }
}

void RollModel::resizeSelected (double dBeats)
{
    if (selection.empty()) return;
    beginEdit();
    for (int id : selection)
        if (auto* n = clip().find (id)) n->lengthBeats = std::max (minLength(), n->lengthBeats + dBeats);
    resolveOverlaps (selection);
    notify (false);
    endEdit();
}

void RollModel::resolveOverlaps (const std::set<int>& ids)
{
    clip().resolveOverlaps (std::vector<int> (ids.begin(), ids.end()));
    pruneSelection();
}

void RollModel::copySelected (bool cut)
{
    if (selection.empty()) return;
    double minStart = std::numeric_limits<double>::max();
    for (int id : selection) if (auto* n = clip().find (id)) minStart = std::min (minStart, n->startBeats);

    clipboard.clear();
    for (int id : selection)
        if (auto* n = clip().find (id)) { roll::Note c = *n; c.startBeats -= minStart; clipboard.push_back (c); }

    if (cut) deleteSelected();
}

void RollModel::paste()
{
    if (clipboard.empty()) return;
    clearSelectionTimeRange();
    beginEdit();
    std::set<int> pasted;
    double newEnd = 0.0;
    for (auto n : clipboard)
    {
        n.startBeats += insertBeat;
        newEnd = std::max (newEnd, n.endBeats());
        pasted.insert (clip().addNote (n));
    }
    extendToFit (newEnd);
    selection = pasted;
    resolveOverlaps (selection);
    notify (true);
    endEdit();
}

void RollModel::setInsertMarker (double beats)
{
    insertBeat = std::clamp (beats, 0.0, clip().length());
    if (onInsertMarker) onInsertMarker (insertBeat);
    sendChangeMessage();
}

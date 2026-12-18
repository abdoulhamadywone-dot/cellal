# Fixes a crash of JUCE 8.0.4 when it draws right-to-left text (Arabic) mixed with numbers or Latin
# words: BidiLine::computeResultVector reverses the order of runs that SheenBidi has already put in
# visual order, and for a right-to-left paragraph it calls std::reverse with its two ends swapped.
# Built with Visual Studio, that reads far outside the buffer and the host (Cubase) closes.
# Fixed upstream in later JUCE versions in the same way: the runs are already in visual order, each run
# is laid out forwards (left-to-right level) or backwards (right-to-left level).
# The patch is applied once to the JUCE sources (idempotent, marked MBAAWKA_BIDI_FIX).

function(dm_patch_juce juce_dir)
    set(file "${juce_dir}/modules/juce_graphics/unicode/juce_UnicodeBidi.cpp")
    if(NOT EXISTS "${file}")
        message(WARNING "[Diagnostic Music] JUCE bidi file not found: ${file}")
        return()
    endif()
    file(READ "${file}" src)
    string(REPLACE "\r\n" "\n" src "${src}")   # a Windows checkout may have CRLF line endings
    string(FIND "${src}" "MBAAWKA_BIDI_FIX" already)
    if(NOT already EQUAL -1)
        message(STATUS "[Diagnostic Music] JUCE right-to-left text fix: already applied")
        return()
    endif()
    string(FIND "${src}" "    static void computeResultVector (SBUInteger offset," begin)
    string(FIND "${src}" "private:\n    ParagraphPtr paragraph;\n    LinePtr line;" end)
    if(begin EQUAL -1 OR end EQUAL -1 OR end LESS begin)
        message(STATUS "[Diagnostic Music] JUCE right-to-left text fix: not needed for this JUCE version")
        return()
    endif()
    string(SUBSTRING "${src}" 0 ${begin} head)
    string(SUBSTRING "${src}" ${end} -1 tail)
    set(fixed [=[    // MBAAWKA_BIDI_FIX: SheenBidi gives the runs of a line in visual order already. Each run is laid
    // out forwards (even level, left to right) or backwards (odd level, right to left). The result is
    // always a permutation of [offset, offset + length): if the runs ever disagree, keep logical order.
    static void computeResultVector (SBUInteger offset,
                                     SBUInteger length,
                                     SBLevel,
                                     Span<const SBRun> runs,
                                     std::vector<size_t>& result)
    {
        result.clear();
        result.reserve ((size_t) length);

        for (const auto& run : runs)
        {
            if (run.level % 2 == 0)
                for (SBUInteger i = 0; i < run.length; ++i)
                    result.push_back ((size_t) (run.offset + i));
            else
                for (SBUInteger i = run.length; i > 0; --i)
                    result.push_back ((size_t) (run.offset + i - 1));
        }

        bool valid = result.size() == (size_t) length;
        std::vector<bool> seen ((size_t) length, false);

        for (auto index : result)
        {
            if (! valid)
                break;

            if (index < (size_t) offset || index >= (size_t) (offset + length) || seen[index - (size_t) offset])
                valid = false;
            else
                seen[index - (size_t) offset] = true;
        }

        if (! valid)
        {
            result.resize ((size_t) length);
            std::iota (result.begin(), result.end(), (size_t) offset);
        }
    }

]=])
    file(WRITE "${file}" "${head}${fixed}${tail}")
    message(STATUS "[Diagnostic Music] JUCE right-to-left text fix: applied to ${file}")
endfunction()

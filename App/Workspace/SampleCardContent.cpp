/**************************************************************************************************/
/** @file       SampleCardContent.cpp
 *  @brief      Rich offline sample Cards, reusable templates, and non-destructive sample upgrades
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

#include "DemoWorkspace.h"
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <cwctype>


/**************************************************************************************************/
/** @name       Anonymous namespace (SampleCardContent.cpp)
 *  @brief      Rich sample-theme selection and enrichment helpers
 *  @details    Builds coherent example content and recognizes pristine built-in Cards before applying sample enrichment.
 */
/**************************************************************************************************/
namespace
{

    /********************************************************************************************/
    /** @struct        Theme
     *  @brief      Groups the cover, guidance, and checklist content for a coherent example
     */
    /********************************************************************************************/
    struct Theme
    {

        std::wstring cover,                /* Versioned cover asset theme key */
            tag,                           /* Primary sample label */
            checklist,                     /* Sample checklist heading */
            outcome,                       /* Sample desired-outcome guidance */
            next,                          /* Sample next-action guidance */
            done,                          /* Sample completion guidance */
            worksheet;                     /* Versioned planning worksheet theme key */
        std::vector<std::wstring> actions; /* Related action controls or retained checklist actions for this component */
    };


    /********************************************************************************************/
    /** @fn         Theme themeFor(demo::Card const& card)
     *  @brief      Chooses coherent sample content based on the example activity title
     *
     *  @param      card  Card whose content is inspected or updated
     */
    /********************************************************************************************/
    Theme themeFor(demo::Card const& card)
    {

        auto title = card.title; /* Display title supplied to the current UI or record */

        std::transform(title.begin(), title.end(), title.begin(), ::towlower);
        /* Case-normalized title keyword predicate for sample theme selection */
        auto has = [&title](wchar_t const* word) {

            return title.find(word) != std::wstring::npos;
        };

        if (has(L"c++") || has(L"ownership") || has(L"study") || has(L"learning") || has(L"reading") || has(L"read ") || has(L"chapter")
            || has(L"questions")) {

            return {L"studio",
                    L"Learning",
                    L"A focused learning session",
                    L"Understand one idea well enough to explain it in your own words.",
                    L"Choose one question, open a short reference, and try a small example.",
                    L"Keep a short explanation, a working example, and one question for next time.",
                    L"learning",
                    {L"Write the question you want to answer", L"Read one focused section", L"Try a small example",
                     L"Explain the idea in your own words", L"Capture a question for the next session"}};
        }

        if (has(L"website") || has(L"project") || has(L"release") || has(L"demo") || has(L"prototype") || has(L"folder") || has(L"goals")) {

            return {L"studio",
                    L"Projects",
                    L"From idea to useful result",
                    L"Produce a small, reviewable result rather than trying to finish the whole project at once.",
                    L"Name the smallest useful deliverable and gather only what is needed to begin.",
                    L"Verify the first result, save the supporting work, and record the next useful improvement.",
                    L"project",
                    {L"Describe the smallest useful outcome", L"Sketch the first version", L"Gather the required references",
                     L"Build or draft one complete step", L"Verify the result and record the next step"}};
        }

        if (has(L"creative") || has(L"sketch") || has(L"hand") || has(L"idea") || has(L"recipe") || has(L"garden") || has(L"inspiration")) {

            return {L"lake",
                    L"Creative",
                    L"Prepare a little creative space",
                    L"Make room for a satisfying experiment, with curiosity more important than a perfect result.",
                    L"Choose a comfortable place and a project small enough for one relaxed session.",
                    L"Keep something you made or noticed and a note about what you would enjoy exploring next.",
                    L"creative",
                    {L"Choose a place and a small creative idea", L"Gather the supplies you need", L"Make or explore for 30 minutes",
                     L"Keep one idea or result worth returning to", L"Leave a little room for discovery"}};
        }

        if (has(L"walk") || has(L"outside") || has(L"rest") || has(L"recharge") || has(L"weekend") || has(L"place") || has(L"break")) {

            return {L"path",
                    L"Wellbeing",
                    L"Make room to recharge",
                    L"Create a little breathing room and finish feeling more present rather than more rushed.",
                    L"Choose a manageable time and a comfortable place; keep the plan flexible.",
                    L"Notice what helped and leave one small idea for a future pause.",
                    L"learning",
                    {L"Choose a comfortable place or route", L"Check what you need before leaving", L"Leave an unhurried block of time",
                     L"Pause and notice your surroundings", L"Write down what helped you recharge"}};
        }

        return {L"path",
                L"Planning",
                L"Turn intention into a next step",
                L"Choose a realistic result that supports what matters in this part of your day.",
                L"Review the context, choose one priority, and make the first step easy to begin.",
                L"Record what moved forward and choose what to carry into the next session.",
                L"project",
                {L"Review the context and available time", L"Choose one useful priority", L"Prepare what you need to begin",
                 L"Make time for the first step", L"Review what changed and choose what comes next"}};
    }


    /********************************************************************************************/
    /** @fn         bool sameLegacyContent(demo::Card const& a, demo::Card const& b)
     *  @brief      Recognizes pristine built-in Card content before one-time enrichment
     *
     *  @param      a  Current saved Card examined for user changes
     *  @param      b  Original built-in Card used as the comparison baseline
     */
    /********************************************************************************************/
    bool sameLegacyContent(demo::Card const& a, demo::Card const& b)
    {

        if (a.title != b.title || a.description != b.description || a.location != b.location || a.start != b.start || a.due != b.due
            || a.labels != b.labels || a.checklists.size() != b.checklists.size() || a.completed || !a.members.empty()
            || !a.comments.empty() || !a.history.empty() || !a.attachments.empty() || !a.coverAttachmentId.empty()) {

            return false;
        }

        for (std::size_t c = 0; c < a.checklists.size(); ++c) { /* Traversal index c; loop continues while c < a.checklists.size() */

            if (a.checklists[c].title != b.checklists[c].title || a.checklists[c].items.size() != b.checklists[c].items.size()) {

                return false;
            }

            /* Traversal index i; loop continues while i < a.checklists[c].items.size() */
            for (std::size_t i = 0; i < a.checklists[c].items.size(); ++i) {

                auto const& x = a.checklists[c].items[i]; /* Checklist action in the first sample being compared */
                auto const& y = b.checklists[c].items[i]; /* Checklist action in the second sample being compared */

                if (x.title != y.title || x.kind != y.kind || x.completed != y.completed || !x.targetCardId.empty() || !x.url.empty()) {

                    return false;
                }
            }
        }

        return true;
    }


    /********************************************************************************************/
    /** @fn         void enrich(demo::Card& card, std::size_t index, std::wstring const& nextCard)
     *  @brief      Adds clearly identified sample planning content without changing the Card identity
     *
     *  @param      card  Card whose content is inspected or updated
     *  @param      index  Position in the currently displayed or serialized collection
     *  @param      nextCard  Stable identity of the related Card in this example collection
     */
    /********************************************************************************************/
    void enrich(demo::Card& card, std::size_t index, std::wstring const& nextCard)
    {

        const auto theme = themeFor(card); /* Coherent cover, labels, guidance, and checklist content for this example */

        if (std::find(card.labels.begin(), card.labels.end(), theme.tag) == card.labels.end()) {

            card.labels.push_back(theme.tag);
        }

        if (std::find(card.labels.begin(), card.labels.end(), L"Example") == card.labels.end()) {

            card.labels.push_back(L"Example");
        }

        card.members = {theme.tag == L"Learning" ? L"Example learner" : L"Example planner"};

        if (theme.tag == L"Projects" && index % 2 == 0) {

            card.members.push_back(L"Example reviewer");
        }

        card.description += L"\n\nOutcome\n" + theme.outcome + L"\n\nA good next step\n" + theme.next
                          + L"\n\nWhat success could look like\n" + theme.done
                          + L"\n\nThis is editable example content. Adapt the plan and assignments to your own life.";
        demo::Checklist checklist{theme.checklist, {}, demo::createId()};

        for (auto const& action : theme.actions) { /* Current action from theme.actions; iteration preserves collection order */

            checklist.items.push_back({action, L"Action", false, demo::createId()});
        }

        if (!nextCard.empty()) {

            checklist.items.push_back({L"Explore the related example Card", L"Linked card", false, demo::createId(), nextCard});
        }

        card.checklists.push_back(std::move(checklist));

        for (auto& existing : card.checklists) { /* Current existing from card.checklists; iteration preserves collection order */

            if (existing.id.empty()) {

                existing.id = demo::createId();
            }

            for (auto& item : existing.items) { /* Current item from existing.items; iteration preserves collection order */

                if (item.id.empty()) {

                    item.id = demo::createId();
                }
            }
        }

        const auto coverId = demo::createId(); /* New attachment identity selected as this Card cover */

        card.attachments.push_back(
            {coverId, L"Example cover - " + theme.cover + L".png", L"plenact-sample-" + theme.cover + L"-v1.png", true});
        card.coverAttachmentId = coverId;

        if (index % 2 == 0) {

            card.attachments.push_back({demo::createId(),
                                        theme.worksheet == L"creative"   ? L"Creative afternoon worksheet.md"
                                        : theme.worksheet == L"learning" ? L"Learning and reflection notes.md"
                                                                         : L"Small project brief.md",
                                        L"plenact-sample-" + theme.worksheet + L"-v1.md", false});
        }

        card.comments.push_back({demo::createId(), L"Example discussion: " + theme.next + L" Keep the first session small enough to enjoy.",
                                 L"Plenact example guide", L""});
    }


    /* Versioned sample assets copied into a new workspace */
    const std::vector<std::wstring> mediaFiles{L"plenact-sample-lake-v1.png",   L"plenact-sample-studio-v1.png",
                                               L"plenact-sample-path-v1.png",   L"plenact-sample-creative-v1.md",
                                               L"plenact-sample-project-v1.md", L"plenact-sample-learning-v1.md"};
}


/********************************************************************************************/
/** @fn         std::vector<demo::List> demo::planningExamples()
 *  @brief      Supplies rich, read-only examples with matching cover and worksheet assets.
 */
/********************************************************************************************/

std::vector<demo::List> demo::planningExamples()
{

    std::vector<List> examples{

        /* Independent built-in examples used for preview and fresh copies */
        {L"example-project",
         L"Plan a project",
         {createCard(L"Picture the outcome", L"Describe who the project serves and what the smallest useful result would be."),
          createCard(L"Choose the first step", L"Turn the outcome into an action you can finish in one focused session."),
          createCard(L"Make time to review", L"Choose a review point to notice progress, remove friction, and adjust the next step.")}},
        {L"example-reflection",
         L"Weekly reflection",
         {createCard(L"Notice what moved forward", L"Look back at completed work, useful experiments, and moments worth remembering."),
          createCard(L"Revisit the Queue", L"Keep what matters, defer what can wait, and release what no longer fits."),
          createCard(L"Name next week's focus", L"Choose a direction that fits your real commitments and available energy.")}},
        {L"example-creative",
         L"Explore an idea",
         {createCard(L"Capture the creative idea",
                     L"Describe the possibility and why it interests you before choosing a tool or a solution."),
          createCard(L"Gather creative inspiration", L"Collect a few references and write what each one helps you notice."),
          createCard(L"Try a small creative experiment", L"Give yourself a short, playful session that answers one useful question.")}}};
    std::size_t index = 0; /* Position in the currently displayed or serialized collection */

    for (auto& list : examples) { /* Current list from examples; iteration preserves collection order */

        for (std::size_t c = 0; c < list.cards.size(); ++c) { /* Traversal index c; loop continues while c < list.cards.size() */

            enrich(list.cards[c], index++, list.cards.size() > 1 ? list.cards[(c + 1) % list.cards.size()].id : L"");
        }
    }

    return examples;
}


/********************************************************************************************/
/** @fn         bool demo::ensureRichSampleContent(Workspace& workspace, Board const& baselineWeek)
 *  @brief      Enriches only pristine built-in Cards once, preserving edited, moved, archived, or deleted content.
 *
 *  @param      workspace  Workspace owning the records used by this operation
 *  @param      baselineWeek  Original built-in weekly Board used to recognize pristine sample content
 */
/********************************************************************************************/

bool demo::ensureRichSampleContent(Workspace& workspace, Board const& baselineWeek)
{

    if (workspace.richSampleContentSeeded) {

        return false;
    }

    Workspace baseline{baselineWeek.id, {baselineWeek}}; /* Unmodified sample workspace used to recognize pristine built-in content */

    ensureDemoWeekLists(baseline.boards[0]);
    ensureDemoBoards(baseline);
    std::size_t index = 0; /* Position in the currently displayed or serialized collection */

    for (auto& board : workspace.boards) { /* Current board from workspace.boards; iteration preserves collection order */

        /* Original built-in Board used to recognize unchanged sample Cards */
        auto sourceBoard = std::find_if(baseline.boards.begin(), baseline.boards.end(), [&board](auto const& b) {

            return b.id == board.id;
        });

        if (sourceBoard == baseline.boards.end()) {

            continue;
        }

        for (auto& list : board.lists) { /* Current list from board.lists; iteration preserves collection order */

            /* Traversal index position; loop continues while position < list.cards.size() */
            for (std::size_t position = 0; position < list.cards.size(); ++position) {

                auto& card         = list.cards[position]; /* Card record being inspected or updated in this operation */
                const Card* source = nullptr;              /* Original record or file retained while preparing the new result */

                // Migration may have renamed a weekday List, but a moved Card is never rewritten.
                /* Current originalList from sourceBoard->lists; iteration preserves collection order */
                for (auto const& originalList : sourceBoard->lists) {

                    if (originalList.id != list.id) {

                        continue;
                    }

                    /* Matching found position in the current retained collection */
                    auto found = std::find_if(originalList.cards.begin(), originalList.cards.end(), [&card](auto const& c) {

                        return c.id == card.id;
                    });

                    if (found != originalList.cards.end()) {

                        source = &*found;
                        break;
                    }
                }

                if (source && sameLegacyContent(card, *source)) {

                    enrich(card, index++, list.cards.size() > 1 ? list.cards[(position + 1) % list.cards.size()].id : L"");
                }
            }
        }
    }

    for (auto const& example : planningExamples()) { /* Current example from planningExamples(); iteration preserves collection order */

        const auto title = L"Example - " + example.title; /* Display title supplied to the current UI or record */

        if (std::none_of(workspace.listTemplates.begin(), workspace.listTemplates.end(), [&title](auto const& t) {

                return t.title == title;
            })) {

            auto preset = copyListForPlanning(example, title); /* Fresh reusable List template with independent owned identities */

            for (std::size_t c = 0; c < preset.cards.size(); ++c) { /* Traversal index c; loop continues while c < preset.cards.size() */

                preset.cards[c].comments = example.cards[c].comments;

                /* Current comment from preset.cards[c].comments; iteration preserves collection order */
                for (auto& comment : preset.cards[c].comments) {

                    comment.id = createId();
                }
            }

            workspace.listTemplates.push_back(std::move(preset));
        }
    }

    workspace.richSampleContentSeeded = true;

    return true;
}


/********************************************************************************************/
/** @fn         bool demo::installSampleMedia(std::wstring const& workspacePath, std::wstring const& bundleDirectory)
 *  @brief      Installs bundled originals without replacing files already present in the local attachment store.
 *
 *  @param      workspacePath  Saved workspace file whose parent owns the local media directory
 *  @param      bundleDirectory  Bundled demo-data directory containing the versioned sample media
 */
/********************************************************************************************/

bool demo::installSampleMedia(std::wstring const& workspacePath, std::wstring const& bundleDirectory)
{

    namespace fs = std::filesystem; /* Filesystem alias for installing bundled sample media. */
    const fs::path source(bundleDirectory);

    for (auto const& name : mediaFiles) { /* Current name from mediaFiles; iteration preserves collection order */

        if (!fs::is_regular_file(source / name)) {

            return false;
        }
    }

    /* Selected target location for the copied or moved content */
    const auto destination = fs::path(workspacePath).parent_path() / L"attachments";

    fs::create_directories(destination);

    for (auto const& name : mediaFiles) { /* Current name from mediaFiles; iteration preserves collection order */

        fs::copy_file(source / name, destination / name, fs::copy_options::skip_existing);
    }

    return true;
}

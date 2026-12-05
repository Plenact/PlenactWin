/**************************************************************************************************/
/** @file       AccountSettings.cpp
 *  @brief      Desktop local profile and planning preference editor
 */
/**************************************************************************************************/

//************************************************************************************************//
//                                            INCLUDES                                            //
//************************************************************************************************//

#include "pch.h"
#include "MainWindow.xaml.h"
#include "UserDataExport.h"
#include <sstream>
#include <array>
#include <filesystem>
#include <exception>

#include <stdexcept>
#include <algorithm>
#include <memory>
#include <vector>
#include <shobjidl.h>
#include <shlwapi.h>
#include <shcore.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <microsoft.ui.xaml.window.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shcore.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;


/**************************************************************************************************/
/** @name       Anonymous namespace (AccountSettings.cpp)
 *  @brief      Local portrait conversion and selection helpers
 *  @details    Decodes stored portraits and uses native file dialogs and image codecs to prepare bounded PNG thumbnails.
 */
/**************************************************************************************************/

namespace
{
    /** @fn         Windows::UI::Color moodPickerColor(std::wstring const& value)
     *  @brief      Convert the verified stored opaque color into a native picker value.
     */
    Windows::UI::Color moodPickerColor(std::wstring const& value)
    {
        auto rgb = std::stoul(value.substr(1), nullptr, 16); /* Verified stored RGB components. */

        return Windows::UI::Color{255, static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb)};
    }


    /** @fn         std::wstring moodPickerValue(Windows::UI::Color const& value)
     *  @brief      Preserve the existing portable RGB representation behind the visual editor.
     */
    std::wstring moodPickerValue(Windows::UI::Color const& value)
    {
        wchar_t text[8]{}; /* Exact opaque #RRGGBB representation; no alpha channel is stored. */
        swprintf_s(text, L"#%02X%02X%02X", static_cast<unsigned>(value.R), static_cast<unsigned>(value.G), static_cast<unsigned>(value.B));

        return text;
    }


    /** @fn         Button moodColorButton(ColorPicker const& picker, std::wstring const& name)
     *  @brief      Show a live swatch and open the native spectrum with visual selection and an editable hex RGB field.
     */
    Button moodColorButton(ColorPicker const& picker, std::wstring const& name)
    {
        picker.IsAlphaEnabled(false);
        picker.IsAlphaSliderVisible(false);
        picker.IsAlphaTextInputVisible(false);
        picker.IsColorChannelTextInputVisible(false);
        picker.IsHexInputVisible(true);
        picker.IsMoreButtonVisible(false);
        picker.IsColorPreviewVisible(true);
        picker.IsColorSliderVisible(true);
        picker.Width(280);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(picker, name + L" color picker");
        Border swatch; /* Live opaque color sample, including after resets. */

        swatch.Width(24);
        swatch.Height(24);
        swatch.CornerRadius(CornerRadius{4, 4, 4, 4});
        swatch.BorderThickness(Thickness{1, 1, 1, 1});
        swatch.BorderBrush(Media::SolidColorBrush(Windows::UI::Color{100, 80, 80, 80}));
        swatch.Background(Media::SolidColorBrush(picker.Color()));
        picker.ColorChanged([weakSwatch = make_weak(swatch)](ColorPicker const&, ColorChangedEventArgs const& args) {

            if (auto sample = weakSwatch.get()) {

                sample.Background(Media::SolidColorBrush(args.NewColor()));
            }

        });

        StackPanel row; /* Named action and color swatch remain compact when the picker is closed. */

        row.Orientation(Orientation::Horizontal);
        row.Spacing(10);
        row.Children().Append(swatch);
        TextBlock label; /* Readable purpose instead of a color code. */

        label.Text(name);
        label.VerticalAlignment(VerticalAlignment::Center);
        row.Children().Append(label);
        Button button; /* Native Button retains keyboard activation and focus indication. */

        button.Content(row);
        button.HorizontalAlignment(HorizontalAlignment::Stretch);
        button.HorizontalContentAlignment(HorizontalAlignment::Left);
        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(button, L"Choose " + name + L" color");
        ToolTipService::SetToolTip(button, box_value(L"Choose " + name + L" color"));
        Flyout flyout; /* Dismiss returns to the settings draft; Save and Cancel still own persistence. */

        flyout.Placement(Controls::Primitives::FlyoutPlacementMode::BottomEdgeAlignedLeft);
        flyout.Content(picker);
        button.Flyout(flyout);

        return button;
    }


    /** @fn         std::wstring chooseUserDataExport(HWND owner)
     *  @brief      Select a user-controlled ZIP destination with native overwrite confirmation
     */
    std::wstring chooseUserDataExport(HWND owner)
    {
        auto picker = create_instance<IFileSaveDialog>(CLSID_FileSaveDialog); /* Native owner-bound save dialog. */
        DWORD options{}; /* Existing shell behavior augmented with explicit filesystem/overwrite rules. */

        check_hresult(picker->GetOptions(&options));
        check_hresult(picker->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT | FOS_STRICTFILETYPES | FOS_NOCHANGEDIR));
        COMDLG_FILTERSPEC type{L"Plenact Windows user data (*.zip)", L"*.zip"}; /* Local archive format. */

        check_hresult(picker->SetFileTypes(1, &type));
        check_hresult(picker->SetDefaultExtension(L"zip"));
        check_hresult(picker->SetFileName(L"Plenact User Data.zip"));
        check_hresult(picker->SetTitle(L"Export User Data"));
        const auto result = picker->Show(owner); /* Cancellation is an ordinary, non-error outcome. */

        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED))

            return {};
        check_hresult(result);
        com_ptr<IShellItem> item; /* User-selected destination. */
        check_hresult(picker->GetResult(item.put()));
        PWSTR raw = nullptr; /* Shell-allocated absolute path; freed after copying. */

        check_hresult(item->GetDisplayName(SIGDN_FILESYSPATH, &raw));
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree); /* Scope-owned shell allocation. */

        return std::wstring(path.get());
    }


    constexpr DWORD maxPortraitBytes = 384 * 1024; /* Maximum accepted encoded portrait payload in bytes */


    /**********************************************************************************************/
    /** @fn         std::vector<BYTE> portraitBytes(std::wstring const&)
     *  @brief      Decodes a locally stored PNG thumbnail for the avatar
     *
     *  @param      photo  Base64-encoded PNG thumbnail stored with the local profile
     */
    /**********************************************************************************************/
    std::vector<BYTE> portraitBytes(std::wstring const& photo)
    {
        DWORD size = 0; /* Number of bytes required by the current buffer */

        if (photo.size() > 512 * 1024
            || !CryptStringToBinaryW(photo.c_str(), static_cast<DWORD>(photo.size()), CRYPT_STRING_BASE64, nullptr, &size, nullptr, nullptr)
            || size > maxPortraitBytes) {

            throw std::runtime_error("The saved profile photo could not be read.");
        }

        std::vector<BYTE> bytes(size); /* Owned binary content used for image decoding or encoding */
        check_bool(CryptStringToBinaryW(photo.c_str(), static_cast<DWORD>(photo.size()), CRYPT_STRING_BASE64, bytes.data(), &size, nullptr,
                                        nullptr));

        return bytes;
    }


    /**********************************************************************************************/
    /** @fn         Media::Imaging::BitmapImage portraitImage(std::wstring const&)
     *  @brief      Loads an avatar from in-memory PNG bytes without a dependency on the source file
     *
     *  @param      photo  Base64-encoded PNG thumbnail decoded into an in-memory image
     */
    /**********************************************************************************************/
    Media::Imaging::BitmapImage portraitImage(std::wstring const& photo)
    {
        auto bytes = portraitBytes(photo); /* Owned binary content used for image decoding or encoding */

        com_ptr<IStream> stream; /* Owned memory stream containing the decoded portrait PNG */
        stream.attach(SHCreateMemStream(bytes.data(), static_cast<UINT>(bytes.size())));

        if (!stream) {

            throw std::runtime_error("The profile photo could not be loaded.");
        }

        /* Random-access image stream retained while the bitmap is initialized */

        Windows::Storage::Streams::IRandomAccessStream random{nullptr};

        check_hresult(CreateRandomAccessStreamOverStream(stream.get(), BSOS_DEFAULT,
                                                         guid_of<Windows::Storage::Streams::IRandomAccessStream>(), put_abi(random)));
        Media::Imaging::BitmapImage image; /* Bitmap or image control used to display the selected local picture */

        image.SetSource(random);

        return image;
    }


    /**********************************************************************************************/
    /** @fn         std::wstring choosePortrait(HWND)
     *  @brief      Selects a local image and stores a small PNG thumbnail with its aspect ratio
     *
     *  @param      owner  Native application window that owns the image picker
     */
    /**********************************************************************************************/
    std::wstring choosePortrait(HWND owner)
    {
        /* Native file-selection dialog associated with the application window */

        auto picker = create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
        /* Native file types or content choices supported by the current picker */

        COMDLG_FILTERSPEC filter{L"Profile photos", L"*.png;*.jpg;*.jpeg;*.bmp"};

        check_hresult(picker->SetFileTypes(1, &filter));
        check_hresult(picker->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST));
        check_hresult(picker->SetTitle(L"Choose a profile photo"));
        auto result = picker->Show(owner); /* Result accumulated for the caller of this operation */

        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {

            return {};
        }

        check_hresult(result);

        com_ptr<IShellItem> selected; /* Selected shell item returned by the image picker */
        check_hresult(picker->GetResult(selected.put()));
        PWSTR filename = nullptr; /* Shell-allocated selected filename; released after copying */

        check_hresult(selected->GetDisplayName(SIGDN_FILESYSPATH, &filename));
        std::wstring path(filename); /* Filesystem location used for the current input or output operation */
        CoTaskMemFree(filename);

        /* Windows Imaging Component factory owning image codec creation */

        auto factory = create_instance<IWICImagingFactory>(CLSID_WICImagingFactory);

        com_ptr<IWICBitmapDecoder> decoder; /* Image decoder for the chosen local portrait */
        check_hresult(
            factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, decoder.put()));
        com_ptr<IWICBitmapFrameDecode> frame; /* Source image frame used for thumbnail generation */
        check_hresult(decoder->GetFrame(0, frame.put()));
        UINT width = 0, /* Source image width in pixels */
            height = 0; /* Source image height in pixels */
        check_hresult(frame->GetSize(&width, &height));

        if (!width || !height) {

            throw std::runtime_error("Choose a photo with a valid image size.");
        }

        /* Aspect-preserving scale capped to avoid enlarging the source photo */

        double scale = (std::min)(1.0, 256.0 / (std::max)(width, height));
        /* Output image width or revealed label width, in the current layout units */

        UINT targetWidth  = (std::max)(1u, static_cast<UINT>(width * scale));
        UINT targetHeight = (std::max)(1u, static_cast<UINT>(height * scale)); /* Scaled portrait height in pixels */

        com_ptr<IWICBitmapScaler> scaler; /* Aspect-preserving thumbnail scaler */
        check_hresult(factory->CreateBitmapScaler(scaler.put()));
        check_hresult(scaler->Initialize(frame.get(), targetWidth, targetHeight, WICBitmapInterpolationModeFant));
        com_ptr<IWICFormatConverter> converter; /* Pixel format converter feeding the PNG encoder */
        check_hresult(factory->CreateFormatConverter(converter.put()));
        check_hresult(converter->Initialize(scaler.get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                            WICBitmapPaletteTypeCustom));

        com_ptr<IStream> output; /* Owned memory stream receiving the encoded thumbnail */
        check_hresult(CreateStreamOnHGlobal(nullptr, TRUE, output.put()));
        com_ptr<IWICBitmapEncoder> encoder; /* PNG encoder for the persisted portrait thumbnail */
        check_hresult(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put()));
        check_hresult(encoder->Initialize(output.get(), WICBitmapEncoderNoCache));
        com_ptr<IWICBitmapFrameEncode> encodedFrame; /* Output PNG frame committed before the thumbnail is stored */
        check_hresult(encoder->CreateNewFrame(encodedFrame.put(), nullptr));
        check_hresult(encodedFrame->Initialize(nullptr));
        check_hresult(encodedFrame->SetSize(targetWidth, targetHeight));
        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA; /* Pixel format selected for the encoded portrait thumbnail */

        check_hresult(encodedFrame->SetPixelFormat(&format));
        check_hresult(encodedFrame->WriteSource(converter.get(), nullptr));
        check_hresult(encodedFrame->Commit());
        check_hresult(encoder->Commit());

        STATSTG info{}; /* Stream metadata supplying the encoded portrait size */

        check_hresult(output->Stat(&info, STATFLAG_NONAME));

        if (info.cbSize.QuadPart > maxPortraitBytes) {

            throw std::runtime_error("Choose a smaller profile photo.");
        }

        check_hresult(output->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr));
        std::vector<BYTE> bytes(static_cast<std::size_t>(info.cbSize.QuadPart));
        ULONG read = 0; /* Number of bytes transferred by the image stream read */

        check_hresult(output->Read(bytes.data(), static_cast<ULONG>(bytes.size()), &read));

        if (read != bytes.size()) {

            throw std::runtime_error("The selected photo could not be read completely.");
        }

        DWORD size = 0; /* Number of bytes required by the current buffer */

        check_bool(CryptBinaryToStringW(bytes.data(), read, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &size));
        std::wstring base64(size, L'\0'); /* Encoded portrait bytes suitable for local JSON storage */
        check_bool(CryptBinaryToStringW(bytes.data(), read, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, base64.data(), &size));
        base64.resize(size);

        if (!base64.empty() && base64.back() == L'\0') {

            base64.pop_back();
        }

        return base64;
    }
}


/**************************************************************************************************/
/** @namespace  winrt::Plenact::implementation
 *  @brief      Local profile and account settings interface
 *  @details    Implements MainWindow profile editing, portrait presentation, and local account/settings interactions.
 */
/**************************************************************************************************/

namespace winrt::Plenact::implementation
{
    /**********************************************************************************************/
    /** @fn         void MainWindow::ProfilePortrait_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Opens the account menu from the expanded circular portrait
     *
     *  @param      sender  Profile button that opened the account editor
     */
    /**********************************************************************************************/
    void MainWindow::ProfilePortrait_Click(Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
    {
        /* Transient menu associated with the current navigation control */

        auto flyout = Primitives::FlyoutBase::GetAttachedFlyout(AccountNavigation());

        flyout.XamlRoot(Root().XamlRoot());
        flyout.ShowAt(sender.as<FrameworkElement>());
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateProfileLayout(bool)
     *  @brief      Alternates between a wide circular portrait and the compact account entry
     *
     *  @param      expanded  Whether the navigation pane is expanded to show the large portrait
     */
    /**********************************************************************************************/
    void MainWindow::updateProfileLayout(bool expanded)
    {
        AccountNavigation().Visibility(expanded ? Visibility::Collapsed : Visibility::Visible);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::updateProfilePortrait()
     *  @brief      Refreshes the expanded portrait and preserves initials if an image is unavailable
     */
    /**********************************************************************************************/
    void MainWindow::updateProfilePortrait()
    {
        ProfilePortrait().DisplayName(m_workspace.profileDisplayName);
        ProfilePortrait().ProfilePicture(nullptr);

        if (!m_workspace.profilePhoto.empty()) {

            try {

                ProfilePortrait().ProfilePicture(portraitImage(m_workspace.profilePhoto));
            } catch (hresult_error const&) {

                // Initials remain available when an image cannot be decoded on this installation.
            } catch (std::exception const&) {

                // Keep the account controls usable with a missing or invalid image.
            }
        }

        updateProfileLayout(DesktopNavigation().IsPaneOpen());
    }


    /** @fn         winrt::fire_and_forget MainWindow::exportUserData(Button, TextBlock, ContentDialog, std::shared_ptr<std::atomic_bool>)
     *  @brief      Export a saved snapshot on a worker thread while keeping account drafts unchanged
     *  @details    Closing settings or the window requests cancellation. Success is reported only after atomic publication.
     */
    winrt::fire_and_forget MainWindow::exportUserData(Button button, TextBlock status, ContentDialog dialog,
                                                      std::shared_ptr<std::atomic_bool> cancelled)
    {
        auto lifetime = get_strong(); /* Keep the window implementation alive through the asynchronous operation. */

        if (m_userDataExportBusy) {

            status.Text(L"Another export is finishing. Please try again shortly.");
            co_return;
        }

        try {

            HWND owner{}; /* Owner for the native save picker. */

            check_hresult(lifetime.as<IWindowNative>()->get_WindowHandle(&owner));
            auto destination = chooseUserDataExport(owner); /* Explicit destination, or empty on cancellation. */

            if (destination.empty()) {

                status.Text(L"Export cancelled.");
                status.StartBringIntoView();
                co_return;
            }

            auto snapshot     = demo::prepareUserDataExport(m_workspace); /* Saved state, independent of visible unsaved profile fields. */
            const auto source = m_workspacePath;                          /* Stable source-store location for attachment discovery. */

            m_userDataExportBusy = true;
            button.IsEnabled(false);
            dialog.IsPrimaryButtonEnabled(false);
            status.Text(L"Exporting saved workspace and attachments... Cancel closes this panel and cancels the export.");
            auto closed = Closed(auto_revoke, [cancelled](auto const&, auto const&) {

                cancelled->store(true);
            }); /* Cancel during shutdown. */

            apartment_context uiThread; /* Return to the UI apartment before changing controls. */
            std::exception_ptr failure; /* Worker failures cross apartments without touching UI controls. */

            co_await resume_background();

            try {

                demo::writeUserDataExport(snapshot, source, destination, [cancelled] {

                    return cancelled->load();
                });

            } catch (...) {

                failure = std::current_exception();
            }

            co_await uiThread;

            if (failure)
                std::rethrow_exception(failure);
            status.Text(L"Export saved: " + destination);
        } catch (demo::UserDataExportCancelled const&) {

            status.Text(L"Export cancelled. No incomplete export was published.");
        } catch (hresult_error const& failure) {

            status.Text(L"Export failed: " + std::wstring(failure.message()));
        } catch (std::exception const& failure) {

            status.Text(L"Export failed: " + to_hstring(failure.what()));
        }

        m_userDataExportBusy = false;
        status.StartBringIntoView();
        button.IsEnabled(true);
        dialog.IsPrimaryButtonEnabled(true);
    }


    /**********************************************************************************************/
    /** @fn         void MainWindow::AccountSettings_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Edits the local profile and settings in one explicitly saved draft
     */
    /**********************************************************************************************/
    void MainWindow::AccountSettings_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (m_workspace.boards.empty()) {

            return;
        }

        ContentDialog dialog; /* Modal editor retaining its draft until Save or Cancel */

        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Account & Settings"));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");

        StackPanel content; /* Child controls owned by the current editor or preview */

        content.Spacing(14);

        /* Shared portrait draft retained by the profile editor callbacks */

        auto photo = std::make_shared<std::wstring>(m_workspace.profilePhoto);
        PersonPicture preview; /* Read-only preview state or portrait control for the current editor */

        preview.Width(96);
        preview.Height(96);
        preview.DisplayName(m_workspace.profileDisplayName);

        if (!photo->empty()) {

            try {

                preview.ProfilePicture(portraitImage(*photo));
            } catch (...) {

                // The user can choose a replacement or clear the saved image.
            }
        }

        content.Children().Append(preview);

        StackPanel photoActions; /* Commands that choose or clear the draft profile picture */

        photoActions.Orientation(Orientation::Horizontal);
        photoActions.Spacing(8);
        Button choose; /* Action that opens the local portrait picker */

        choose.Content(box_value(L"Choose photo"));
        photoActions.Children().Append(choose);
        Button clear; /* Action that restores the initials-based portrait */

        clear.Content(box_value(L"Use initials"));
        photoActions.Children().Append(clear);
        content.Children().Append(photoActions);

        TextBox name; /* Display name or retained field text used by this component */

        name.Header(box_value(L"Display name"));
        name.PlaceholderText(L"Your name");
        name.MaxLength(120);
        name.Text(m_workspace.profileDisplayName);
        content.Children().Append(name);

        TextBlock status; /* Native operation status or user-facing progress text */

        status.Text(L"Your profile and plans are stored locally on this PC.");
        status.TextWrapping(TextWrapping::Wrap);
        content.Children().Append(status);

        ComboBox weekStart; /* Editor selection for Sunday or Monday weekday ordering */

        weekStart.Header(box_value(L"Week starts on"));
        weekStart.Items().Append(box_value(L"Monday"));
        weekStart.Items().Append(box_value(L"Sunday"));
        weekStart.SelectedIndex(m_workspace.weekStartsOnSunday ? 1 : 0);
        content.Children().Append(weekStart);

        TextBlock error; /* Failure details or inline error control used by the current operation */

        error.TextWrapping(TextWrapping::Wrap);
        error.Visibility(Visibility::Collapsed);


        TextBlock appearanceHeading; /* Compact entry to the four optional customization panels. */

        appearanceHeading.Text(L"Appearance - Daily moods");
        appearanceHeading.FontSize(18);
        content.Children().Append(appearanceHeading);
        TextBlock appearanceHelp; /* Explain draft preview and local scheduling. */

        appearanceHelp.Text(L"Follow your local day, or keep a favorite mood. Customize a mood below, then Preview. "
                            L"Save keeps changes; Cancel restores your saved appearance.");
        appearanceHelp.TextWrapping(TextWrapping::Wrap);
        content.Children().Append(appearanceHelp);
        ComboBox appearanceMode; /* Automatic schedule or fixed mood. */

        appearanceMode.Header(box_value(L"Daily mood"));

        for (auto label : {L"Follow the day", L"Morning - Begin", L"Day - Focus", L"Evening - Gather", L"Night - Rest"})
            appearanceMode.Items().Append(box_value(label));
        appearanceMode.SelectedIndex(m_workspace.appearance.mode);
        content.Children().Append(appearanceMode);


        struct MoodEditor
        {
            TextBox start;     /* Local HH:mm boundary. */
            ColorPicker first; /* Upper-left opaque color draft. */
            ColorPicker last;  /* Lower-right opaque color draft. */
            TextBox title;     /* Window phrase. */
            TextBox subtitles; /* One encouragement per line. */
        };


        std::array<MoodEditor, 4> editors; /* Controls retain unsaved values independently of the workspace. */
        auto fill = [](MoodEditor const& editor, demo::DailyMood const& mood) {

            wchar_t time[6]{}; /* Canonical 24-hour display. */
            swprintf_s(time, L"%02d:%02d", mood.startMinute / 60, mood.startMinute % 60);
            editor.start.Text(time);
            editor.first.Color(moodPickerColor(mood.firstColor));
            editor.last.Color(moodPickerColor(mood.lastColor));
            editor.title.Text(mood.title);
            std::wstring lines; /* Ordered subtitle collection. */

            for (auto const& line : mood.subtitles) {

                if (!lines.empty())
                    lines += L"\r\n";
                lines += line;
            }

            editor.subtitles.Text(lines);
        };

        auto readAppearance = [editors, appearanceMode] {

            demo::DailyAppearance draft; /* Complete isolated settings snapshot. */
            draft.mode = appearanceMode.SelectedIndex();

            for (size_t i = 0; i < editors.size(); ++i) {

                auto const& editor = editors[i];     /* One phase's inputs. */
                auto& mood         = draft.moods[i]; /* Parsed destination. */

                std::wstring time(editor.start.Text()); /* Require HH:mm, avoiding locale ambiguity. */

                if (time.size() != 5 || time[2] != L':' || time[0] < L'0' || time[0] > L'2' || time[1] < L'0' || time[1] > L'9'
                    || time[3] < L'0' || time[3] > L'5' || time[4] < L'0' || time[4] > L'9')

                    throw std::runtime_error("Use 24-hour start times, HH:mm (for example 06:00).");
                int hour = (time[0] - L'0') * 10 + time[1] - L'0'; /* Parsed hour. */

                if (hour > 23)

                    throw std::runtime_error("Hours must be between 00 and 23.");
                mood.startMinute = hour * 60 + (time[3] - L'0') * 10 + time[4] - L'0';
                mood.firstColor  = moodPickerValue(editor.first.Color());
                mood.lastColor   = moodPickerValue(editor.last.Color());
                mood.title       = editor.title.Text();
                mood.subtitles   = demo::splitMoodSubtitles(std::wstring(editor.subtitles.Text()));
            }

            demo::verifyAppearance(draft);

            return draft;
        };

        std::array<wchar_t const*, 4> moodNames{L"Morning - Begin", L"Day - Focus", L"Evening - Gather",
                                                L"Night - Rest"}; /* Stable phase order. */

        for (size_t i = 0; i < editors.size(); ++i) {

            auto editor = editors[i]; /* Native controls are shared handles. */
            Expander section;         /* Customization remains tucked away until requested. */

            section.Header(box_value(moodNames[i]));
            section.HorizontalAlignment(HorizontalAlignment::Stretch);
            StackPanel fields; /* Editable phase values. */

            fields.Spacing(10);
            editor.start.Header(box_value(L"Starts at (24-hour HH:mm)"));
            editor.start.MaxLength(5);
            editor.title.Header(box_value(L"Window title phrase"));
            editor.title.MaxLength(160);
            editor.subtitles.Header(box_value(L"Subtitles (one per line, up to 20)"));
            editor.subtitles.AcceptsReturn(true);
            editor.subtitles.TextWrapping(TextWrapping::Wrap);
            editor.subtitles.MaxLength(5000);
            fill(editor, m_workspace.appearance.moods[i]);
            fields.Children().Append(editor.start);
            fields.Children().Append(moodColorButton(editor.first, L"Background start"));
            fields.Children().Append(moodColorButton(editor.last, L"Background end"));
            fields.Children().Append(editor.title);
            fields.Children().Append(editor.subtitles);
            Button previewMood; /* Explicit preview does not write user data. */

            previewMood.Content(box_value(L"Preview this mood"));
            previewMood.Click([this, readAppearance, i, error](auto const&, auto const&) {

                try {

                    auto draft = readAppearance(); /* Only verified palettes reach rendering. */

                    m_appearancePreview = true;
                    applyAppearance(draft, static_cast<int>(i));
                    error.Visibility(Visibility::Collapsed);
                } catch (std::exception const& failure) {

                    error.Text(to_hstring(failure.what()));
                    error.Visibility(Visibility::Visible);
                }

            });

            fields.Children().Append(previewMood);
            Button resetMood; /* Reset remains an unsaved draft. */

            resetMood.Content(box_value(L"Reset this mood"));
            resetMood.Click([fill, editor, i](auto const&, auto const&) {

                fill(editor, demo::DailyAppearance{}.moods[i]);
            });

            fields.Children().Append(resetMood);
            section.Content(fields);
            content.Children().Append(section);
        }

        Button resetAppearance; /* All defaults, still reversible with Cancel. */

        resetAppearance.Content(box_value(L"Reset all moods"));
        resetAppearance.Click([fill, editors, appearanceMode](auto const&, auto const&) {

            demo::DailyAppearance defaults; /* Original Plenact presets and schedule. */
            appearanceMode.SelectedIndex(0);

            for (size_t i = 0; i < editors.size(); ++i)
                fill(editors[i], defaults.moods[i]);
        });

        content.Children().Append(resetAppearance);
        Button previewSchedule; /* Preview fixed selection or the current automatic phase. */

        previewSchedule.Content(box_value(L"Preview selected setting"));
        previewSchedule.Click([this, readAppearance, error](auto const&, auto const&) {

            try {

                auto draft = readAppearance(); /* Complete verified draft. */

                m_appearancePreview = true;
                applyAppearance(draft);
                error.Visibility(Visibility::Collapsed);
            } catch (std::exception const& failure) {

                error.Text(to_hstring(failure.what()));
                error.Visibility(Visibility::Visible);
            }

        });

        content.Children().Append(previewSchedule);
        dialog.Closed([this](auto const&, auto const&) {

            m_appearancePreview = false;
            updateSlogan();
        });

        TextBlock dataHeading; /* Account section label for locally owned user data. */

        dataHeading.Text(L"Your Data");
        dataHeading.FontSize(18);
        content.Children().Append(dataHeading);
        TextBlock exportDescription; /* Clarify exactly which saved values are captured. */

        exportDescription.Text(
            L"Export your saved Windows workspace, profile, and attachment files to a ZIP. Save profile changes first to include them.");
        exportDescription.TextWrapping(TextWrapping::Wrap);
        content.Children().Append(exportDescription);
        Button exportButton; /* Whole-workspace export entry point. */

        exportButton.Content(box_value(L"Export User Data"));
        content.Children().Append(exportButton);
        TextBlock exportStatus; /* Inline progress, cancellation, and success/failure outcome. */

        exportStatus.TextWrapping(TextWrapping::Wrap);
        content.Children().Append(exportStatus);
        auto exportCancelled = std::make_shared<std::atomic_bool>(false); /* Settings closure cancels any associated worker. */

        dialog.Closing([exportCancelled](auto const&, ContentDialogClosingEventArgs const&) {

            exportCancelled->store(true);
        });

        exportButton.Click(
            [this, exportStatus, weakDialog = make_weak(dialog), exportCancelled](auto const& sender, RoutedEventArgs const&) {

                if (auto openDialog = weakDialog.get()) {

                    exportUserData(sender.template as<Button>(), exportStatus, openDialog, exportCancelled);
                }

            });

        name.TextChanged([preview](auto const& sender, TextChangedEventArgs const&) {

            preview.DisplayName(sender.template as<TextBox>().Text());
        });

        clear.Click([photo, preview](auto const&, RoutedEventArgs const&) {

            photo->clear();
            preview.ProfilePicture(nullptr);
        });

        choose.Click([this, photo, preview, error](auto const&, RoutedEventArgs const&) {

            try {

                HWND owner = nullptr; /* Native owner window for the Windows file dialog */

                check_hresult(get_strong().as<IWindowNative>()->get_WindowHandle(&owner));
                auto selected = choosePortrait(owner); /* Selected input, record, or identity retained before rebuilding the UI */

                if (!selected.empty()) {

                    auto image = portraitImage(selected); /* Bitmap or image control used to display the selected local picture */

                    *photo = std::move(selected);
                    preview.ProfilePicture(image);
                    error.Visibility(Visibility::Collapsed);
                }

            } catch (hresult_error const& failure) {

                error.Text(failure.message());
                error.Visibility(Visibility::Visible);
            } catch (std::exception const& failure) {

                error.Text(to_hstring(failure.what()));
                error.Visibility(Visibility::Visible);
            }

        });


        ScrollViewer scroll; /* Scrollable container for content that can exceed the viewport */

        scroll.MaxHeight((std::max)(200.0, (std::min)(460.0, Root().ActualHeight() - 220)));
        scroll.Content(content);
        StackPanel dialogBody; /* Keep errors outside the scrolling editor, beside Save and Cancel. */

        dialogBody.Spacing(8);
        dialogBody.Children().Append(scroll);
        error.MaxHeight(64);
        dialogBody.Children().Append(error);
        dialog.Content(dialogBody);
        dialog.PrimaryButtonClick([this, name, weekStart, error, photo, readAppearance](auto const&,
                                                                                        ContentDialogButtonClickEventArgs const& args) {

            try {

                auto displayName = std::wstring(name.Text());                 /* Editable profile name, normalized before it is persisted */
                auto first       = displayName.find_first_not_of(L" \t\r\n"); /* Beginning of the retained non-whitespace range */

                displayName = first == std::wstring::npos ? std::wstring{}
                                                          : displayName.substr(first, displayName.find_last_not_of(L" \t\r\n") - first + 1);

                auto updated = m_workspace; /* Independent workspace draft; persisted before replacing live state */

                updated.appearance         = readAppearance();
                updated.profileDisplayName = std::move(displayName);
                updated.profilePhoto       = *photo;
                updated.weekStartsOnSunday = weekStart.SelectedIndex() == 1;
                commitWorkspace(std::move(updated));
            } catch (hresult_error const& failure) {

                error.Text(failure.message());
                error.Visibility(Visibility::Visible);
                args.Cancel(true);
            } catch (std::exception const& failure) {

                error.Text(to_hstring(failure.what()));
                error.Visibility(Visibility::Visible);
                args.Cancel(true);
            }

        });

        dialog.ShowAsync();
    }
}

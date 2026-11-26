/**************************************************************************************************/
/** @file       AccountSettings.cpp
 *  @brief      Desktop local profile and planning preference editor
 */
/**************************************************************************************************/
#include "pch.h"
#include "MainWindow.xaml.h"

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

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shcore.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace
{
    constexpr DWORD maxPortraitBytes = 384 * 1024;

    /**********************************************************************************************/
    /** @fcn        std::vector<BYTE> portraitBytes(std::wstring const&)
     *  @brief      Decodes a locally stored PNG thumbnail for the avatar
     */
    /**********************************************************************************************/
    std::vector<BYTE> portraitBytes(std::wstring const& photo)
    {
        DWORD size = 0;
        if (photo.size() > 512 * 1024
            || !CryptStringToBinaryW(photo.c_str(), static_cast<DWORD>(photo.size()), CRYPT_STRING_BASE64, nullptr, &size, nullptr, nullptr)
            || size > maxPortraitBytes) {
            throw std::runtime_error("The saved profile photo could not be read.");
        }
        std::vector<BYTE> bytes(size);
        check_bool(CryptStringToBinaryW(photo.c_str(), static_cast<DWORD>(photo.size()), CRYPT_STRING_BASE64,
                                       bytes.data(), &size, nullptr, nullptr));
        return bytes;
    }

    /**********************************************************************************************/
    /** @fcn        Media::Imaging::BitmapImage portraitImage(std::wstring const&)
     *  @brief      Loads an avatar from in-memory PNG bytes without a dependency on the source file
     */
    /**********************************************************************************************/
    Media::Imaging::BitmapImage portraitImage(std::wstring const& photo)
    {
        auto bytes = portraitBytes(photo);
        com_ptr<IStream> stream;
        stream.attach(SHCreateMemStream(bytes.data(), static_cast<UINT>(bytes.size())));
        if (!stream) {
            throw std::runtime_error("The profile photo could not be loaded.");
        }
        Windows::Storage::Streams::IRandomAccessStream random{nullptr};
        check_hresult(CreateRandomAccessStreamOverStream(stream.get(), BSOS_DEFAULT, guid_of<Windows::Storage::Streams::IRandomAccessStream>(),
                                                        put_abi(random)));
        Media::Imaging::BitmapImage image;
        image.SetSource(random);
        return image;
    }

    /**********************************************************************************************/
    /** @fcn        std::wstring choosePortrait(HWND)
     *  @brief      Selects a local image and stores a small PNG thumbnail with its aspect ratio
     */
    /**********************************************************************************************/
    std::wstring choosePortrait(HWND owner)
    {
        auto picker = create_instance<IFileOpenDialog>(CLSID_FileOpenDialog);
        COMDLG_FILTERSPEC filter{L"Profile photos", L"*.png;*.jpg;*.jpeg;*.bmp"};
        check_hresult(picker->SetFileTypes(1, &filter));
        check_hresult(picker->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST));
        check_hresult(picker->SetTitle(L"Choose a profile photo"));
        auto result = picker->Show(owner);
        if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            return {};
        }
        check_hresult(result);

        com_ptr<IShellItem> selected;
        check_hresult(picker->GetResult(selected.put()));
        PWSTR filename = nullptr;
        check_hresult(selected->GetDisplayName(SIGDN_FILESYSPATH, &filename));
        std::wstring path(filename);
        CoTaskMemFree(filename);

        auto factory = create_instance<IWICImagingFactory>(CLSID_WICImagingFactory);
        com_ptr<IWICBitmapDecoder> decoder;
        check_hresult(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, decoder.put()));
        com_ptr<IWICBitmapFrameDecode> frame;
        check_hresult(decoder->GetFrame(0, frame.put()));
        UINT width = 0, height = 0;
        check_hresult(frame->GetSize(&width, &height));
        if (!width || !height) {
            throw std::runtime_error("Choose a photo with a valid image size.");
        }
        double scale = (std::min)(1.0, 256.0 / (std::max)(width, height));
        UINT targetWidth = (std::max)(1u, static_cast<UINT>(width * scale));
        UINT targetHeight = (std::max)(1u, static_cast<UINT>(height * scale));

        com_ptr<IWICBitmapScaler> scaler;
        check_hresult(factory->CreateBitmapScaler(scaler.put()));
        check_hresult(scaler->Initialize(frame.get(), targetWidth, targetHeight, WICBitmapInterpolationModeFant));
        com_ptr<IWICFormatConverter> converter;
        check_hresult(factory->CreateFormatConverter(converter.put()));
        check_hresult(converter->Initialize(scaler.get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                            WICBitmapPaletteTypeCustom));

        com_ptr<IStream> output;
        check_hresult(CreateStreamOnHGlobal(nullptr, TRUE, output.put()));
        com_ptr<IWICBitmapEncoder> encoder;
        check_hresult(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.put()));
        check_hresult(encoder->Initialize(output.get(), WICBitmapEncoderNoCache));
        com_ptr<IWICBitmapFrameEncode> encodedFrame;
        check_hresult(encoder->CreateNewFrame(encodedFrame.put(), nullptr));
        check_hresult(encodedFrame->Initialize(nullptr));
        check_hresult(encodedFrame->SetSize(targetWidth, targetHeight));
        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        check_hresult(encodedFrame->SetPixelFormat(&format));
        check_hresult(encodedFrame->WriteSource(converter.get(), nullptr));
        check_hresult(encodedFrame->Commit());
        check_hresult(encoder->Commit());

        STATSTG info{};
        check_hresult(output->Stat(&info, STATFLAG_NONAME));
        if (info.cbSize.QuadPart > maxPortraitBytes) {
            throw std::runtime_error("Choose a smaller profile photo.");
        }
        check_hresult(output->Seek(LARGE_INTEGER{}, STREAM_SEEK_SET, nullptr));
        std::vector<BYTE> bytes(static_cast<std::size_t>(info.cbSize.QuadPart));
        ULONG read = 0;
        check_hresult(output->Read(bytes.data(), static_cast<ULONG>(bytes.size()), &read));
        if (read != bytes.size()) {
            throw std::runtime_error("The selected photo could not be read completely.");
        }
        DWORD size = 0;
        check_bool(CryptBinaryToStringW(bytes.data(), read, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &size));
        std::wstring base64(size, L'\0');
        check_bool(CryptBinaryToStringW(bytes.data(), read, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, base64.data(), &size));
        base64.resize(size);
        if (!base64.empty() && base64.back() == L'\0') {
            base64.pop_back();
        }
        return base64;
    }
}

namespace winrt::Plenact::implementation
{
    /**********************************************************************************************/
    /** @fcn        void MainWindow::ProfilePortrait_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Opens the account menu from the expanded circular portrait
     */
    /**********************************************************************************************/
    void MainWindow::ProfilePortrait_Click(Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
    {
        auto flyout = Primitives::FlyoutBase::GetAttachedFlyout(AccountNavigation());
        flyout.XamlRoot(Root().XamlRoot());
        flyout.ShowAt(sender.as<FrameworkElement>());
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::updateProfileLayout(bool)
     *  @brief      Alternates between a wide circular portrait and the compact account entry
     */
    /**********************************************************************************************/
    void MainWindow::updateProfileLayout(bool expanded)
    {
        AccountNavigation().Visibility(expanded ? Visibility::Collapsed : Visibility::Visible);
    }

    /**********************************************************************************************/
    /** @fcn        void MainWindow::updateProfilePortrait()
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


    /**********************************************************************************************/
    /** @fcn        void MainWindow::AccountSettings_Click(IInspectable const&, RoutedEventArgs const&)
     *  @brief      Edits the local profile and settings in one explicitly saved draft
     */
    /**********************************************************************************************/
    void MainWindow::AccountSettings_Click(Windows::Foundation::IInspectable const&, RoutedEventArgs const&)
    {
        if (m_workspace.boards.empty()) {
            return;
        }

        ContentDialog dialog;
        dialog.XamlRoot(Root().XamlRoot());
        dialog.Title(box_value(L"Account & Settings"));
        dialog.PrimaryButtonText(L"Save");
        dialog.CloseButtonText(L"Cancel");

        StackPanel content;
        content.Spacing(14);

        auto photo = std::make_shared<std::wstring>(m_workspace.profilePhoto);
        PersonPicture preview;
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

        StackPanel photoActions;
        photoActions.Orientation(Orientation::Horizontal);
        photoActions.Spacing(8);
        Button choose;
        choose.Content(box_value(L"Choose photo"));
        photoActions.Children().Append(choose);
        Button clear;
        clear.Content(box_value(L"Use initials"));
        photoActions.Children().Append(clear);
        content.Children().Append(photoActions);

        TextBox name;
        name.Header(box_value(L"Display name"));
        name.PlaceholderText(L"Your name");
        name.MaxLength(120);
        name.Text(m_workspace.profileDisplayName);
        content.Children().Append(name);

        TextBlock status;
        status.Text(L"Your profile and plans are stored locally on this PC.");
        status.TextWrapping(TextWrapping::Wrap);
        content.Children().Append(status);

        ComboBox weekStart;
        weekStart.Header(box_value(L"Week starts on"));
        weekStart.Items().Append(box_value(L"Monday"));
        weekStart.Items().Append(box_value(L"Sunday"));
        weekStart.SelectedIndex(m_workspace.weekStartsOnSunday ? 1 : 0);
        content.Children().Append(weekStart);

        TextBlock error;
        error.TextWrapping(TextWrapping::Wrap);
        error.Visibility(Visibility::Collapsed);
        content.Children().Append(error);

        name.TextChanged([preview](auto const& sender, TextChangedEventArgs const&) {
            preview.DisplayName(sender.template as<TextBox>().Text());
        });
        clear.Click([photo, preview](auto const&, RoutedEventArgs const&) {
            photo->clear();
            preview.ProfilePicture(nullptr);
        });
        choose.Click([this, photo, preview, error](auto const&, RoutedEventArgs const&) {
            try {
                HWND owner = nullptr;
                check_hresult(get_strong().as<IWindowNative>()->get_WindowHandle(&owner));
                auto selected = choosePortrait(owner);
                if (!selected.empty()) {
                    auto image = portraitImage(selected);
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



        ScrollViewer scroll;
        scroll.MaxHeight((std::max)(200.0, (std::min)(460.0, Root().ActualHeight() - 220)));
        scroll.Content(content);
        dialog.Content(scroll);
        dialog.PrimaryButtonClick([this, name, weekStart, error, photo](auto const&, ContentDialogButtonClickEventArgs const& args) {
            try {
                auto displayName = std::wstring(name.Text());
                auto first = displayName.find_first_not_of(L" \t\r\n");
                displayName = first == std::wstring::npos ? std::wstring{}
                    : displayName.substr(first, displayName.find_last_not_of(L" \t\r\n") - first + 1);

                auto updated = m_workspace;
                updated.profileDisplayName = std::move(displayName);
                updated.profilePhoto = *photo;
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

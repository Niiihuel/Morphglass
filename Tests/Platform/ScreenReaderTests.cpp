//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

// Operates KitGallery through UI Automation, as Narrator does: `MorphglassScreenReaderTests
// path/to/KitGallery`. ScreenReaderTests.py does the same on Linux.

#include <windows.h>
// After it.
#include <uiautomation.h>
#include <chrono>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace {
void require(bool value, const std::string &message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

template <typename Find> auto waitFor(const std::string &what, Find &&find) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (true) {
        if (auto found = find()) {
            return found;
        }
        require(std::chrono::steady_clock::now() < end, "There is no " + what);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

std::string narrow(const std::wstring &text) {
    return {text.begin(), text.end()};
}

// A gallery of this test, which ends with it.
class Gallery {
    public:
    Gallery(const std::string &path, const std::string &page) {
        STARTUPINFOA startup{};
        startup.cb = sizeof(startup);
        std::string command = "\"" + path + "\" \"" + page + "\"";
        require(
            CreateProcessA(
                nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process_
            ) != FALSE,
            "The gallery did not start"
        );
    }

    ~Gallery() {
        TerminateProcess(process_.hProcess, 0);
        WaitForSingleObject(process_.hProcess, INFINITE);
        CloseHandle(process_.hThread);
        CloseHandle(process_.hProcess);
    }

    Gallery(const Gallery &) = delete;
    Gallery &operator=(const Gallery &) = delete;

    HWND window() const {
        struct Search {
            DWORD process;
            HWND found;
        } search{process_.dwProcessId, nullptr};

        EnumWindows(
            [](HWND window, LPARAM data) -> BOOL {
                auto &search = *reinterpret_cast<Search *>(data);
                DWORD process = 0;
                GetWindowThreadProcessId(window, &process);
                if (process == search.process && IsWindowVisible(window)) {
                    search.found = window;
                }
                return search.found == nullptr;
            },
            reinterpret_cast<LPARAM>(&search)
        );
        return search.found;
    }

    private:
    PROCESS_INFORMATION process_{};
};

class Reader {
    public:
    explicit Reader(HWND window) : window_(window) {
        require(
            SUCCEEDED(CoCreateInstance(
                __uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation_)
            )),
            "There is no UI Automation"
        );
    }

    ComPtr<IUIAutomationElement> get(CONTROLTYPEID type, const std::wstring &name) const {
        return waitFor("element of type " + std::to_string(type) + " named " + narrow(name), [&] {
            return find(type, name);
        });
    }

    private:
    // shortcut: asks for each one's type and name, as Wine finds nothing by two conditions at once.
    ComPtr<IUIAutomationElement> find(CONTROLTYPEID type, const std::wstring &name) const {
        ComPtr<IUIAutomationElement> root;
        ComPtr<IUIAutomationCondition> all;
        ComPtr<IUIAutomationElementArray> elements;
        int count = 0;
        if (FAILED(automation_->ElementFromHandle(window_, &root)) || !root ||
            FAILED(automation_->CreateTrueCondition(&all)) ||
            FAILED(root->FindAll(TreeScope_Subtree, all.Get(), &elements)) || !elements) {
            return nullptr;
        }
        elements->get_Length(&count);
        for (int index = 0; index < count; ++index) {
            ComPtr<IUIAutomationElement> element;
            CONTROLTYPEID elementType = 0;
            BSTR elementName = nullptr;
            if (FAILED(elements->GetElement(index, &element)) ||
                FAILED(element->get_CurrentControlType(&elementType)) || elementType != type ||
                FAILED(element->get_CurrentName(&elementName))) {
                continue; // It changed meanwhile.
            }
            const bool matches = name == (elementName ? elementName : L"");
            SysFreeString(elementName);
            if (matches) {
                return element;
            }
        }
        return nullptr;
    }

    HWND window_;
    ComPtr<IUIAutomation> automation_;
};

bool is(IUIAutomationElement &element, PROPERTYID property) {
    VARIANT value;
    VariantInit(&value);
    const bool result = SUCCEEDED(element.GetCurrentPropertyValueEx(property, TRUE, &value)) &&
                        value.vt == VT_BOOL && value.boolVal != VARIANT_FALSE;
    VariantClear(&value);
    return result;
}

template <typename Pattern> ComPtr<Pattern> pattern(IUIAutomationElement &element, PATTERNID identifier) {
    ComPtr<IUnknown> unknown;
    ComPtr<Pattern> result;
    if (SUCCEEDED(element.GetCurrentPattern(identifier, &unknown)) && unknown) {
        unknown.As(&result);
    }
    require(result != nullptr, "An element cannot do what its role says: " + std::to_string(identifier));
    return result;
}

std::wstring valueOf(IUIAutomationElement &element) {
    BSTR text = nullptr;
    pattern<IUIAutomationValuePattern>(element, UIA_ValuePatternId)->get_CurrentValue(&text);
    const std::wstring result = text ? text : L"";
    SysFreeString(text);
    return result;
}

void click(IUIAutomationElement &element) {
    require(
        SUCCEEDED(pattern<IUIAutomationInvokePattern>(element, UIA_InvokePatternId)->Invoke()),
        "A button cannot be clicked"
    );
}

void read(const Reader &reader) {
    reader.get(UIA_WindowControlTypeId, L"Morphglass Gallery");
    reader.get(UIA_TextControlTypeId, L"Text Field");
    reader.get(UIA_ListItemControlTypeId, L"Form");
    const auto button = reader.get(UIA_ButtonControlTypeId, L"Clear Text");
    const auto field = reader.get(UIA_EditControlTypeId, L"Tinted");
    require(is(*field.Get(), UIA_IsKeyboardFocusablePropertyId), "A field cannot take the focus");
    // The button is at the end of its field.
    RECT inner{};
    RECT outer{};
    button->get_CurrentBoundingRectangle(&inner);
    field->get_CurrentBoundingRectangle(&outer);
    require(
        inner.right > inner.left && inner.left > outer.left && inner.right <= outer.right &&
            inner.top >= outer.top && inner.bottom <= outer.bottom,
        "The elements are not where they are seen"
    );
}

void operate(const Reader &reader) {
    const auto name = reader.get(UIA_EditControlTypeId, L"Name");
    require(SUCCEEDED(name->SetFocus()), "A field does not take the focus");
    waitFor("field with the focus", [&] { return is(*name.Get(), UIA_HasKeyboardFocusPropertyId); });
    const auto field = reader.get(UIA_EditControlTypeId, L"Tinted");
    require(valueOf(*field.Get()) == L"Always with a clear button", "A field does not give its text");
    click(*reader.get(UIA_ButtonControlTypeId, L"Clear Text").Get());
    waitFor("field without text", [&] { return valueOf(*field.Get()).empty(); });
    BSTR text = SysAllocString(L"Written");
    const auto written = pattern<IUIAutomationValuePattern>(*field.Get(), UIA_ValuePatternId)->SetValue(text);
    SysFreeString(text);
    require(SUCCEEDED(written), "A field does not take a text");
    waitFor("field with a text", [&] { return valueOf(*field.Get()) == L"Written"; });

    // A row of the sidebar, and the page it opens.
    click(*reader.get(UIA_ListItemControlTypeId, L"Form").Get());
    reader.get(UIA_TextControlTypeId, L"Form");
    const auto toggle = pattern<IUIAutomationTogglePattern>(
        *reader.get(UIA_ButtonControlTypeId, L"Public").Get(), UIA_TogglePatternId
    );
    const auto state = [&] {
        ToggleState result = ToggleState_Indeterminate;
        toggle->get_CurrentToggleState(&result);
        return result;
    };
    require(state() == ToggleState_On, "A switch that is on does not say it");
    require(SUCCEEDED(toggle->Toggle()), "A switch cannot be toggled");
    waitFor("switch that is off", [&] { return state() == ToggleState_Off; });
    const auto slider = pattern<IUIAutomationRangeValuePattern>(
        *reader.get(UIA_SliderControlTypeId, L"Volume").Get(), UIA_RangeValuePatternId
    );
    double maximum = 0;
    slider->get_CurrentMaximum(&maximum);
    require(maximum > 0 && SUCCEEDED(slider->SetValue(maximum)), "A slider does not take a value");
    waitFor("slider at its end", [&] {
        double value = 0;
        slider->get_CurrentValue(&value);
        return value == maximum;
    });
}

// Wine reads and cannot operate.
bool canOperate(const Reader &reader) {
    ComPtr<IUnknown> unknown;
    return reader.get(UIA_ButtonControlTypeId, L"Clear Text")
               ->GetCurrentPattern(UIA_InvokePatternId, &unknown) != E_NOTIMPL;
}
} // namespace

int main(int argc, char **argv) {
    if (argc < 2 || FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        return 1;
    }
    try {
        const Gallery gallery(argv[1], "Text Field");
        const Reader reader(waitFor("window", [&] { return gallery.window(); }));
        read(reader);
        if (canOperate(reader)) {
            operate(reader);
        } else {
            std::cout << "Skipped: this system's UI Automation cannot operate, only read\n";
        }
        std::cout << "The screen reader's tests passed\n";
    } catch (const std::exception &error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    return 0;
}

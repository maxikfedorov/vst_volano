#include "ui/LayoutManager.h"
#include "BinaryData.h"

namespace volante
{

LayoutManager::LayoutManager() = default;

juce::String LayoutManager::getEmbeddedJson()
{
    return juce::String::fromUTF8 (BinaryData::layout_json, BinaryData::layout_jsonSize);
}

juce::File LayoutManager::getDefaultSaveFile()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("FEDOROV")
        .getChildFile ("VOLANO")
        .getChildFile ("layout.json");
}

bool LayoutManager::loadFromJson (const juce::String& jsonText, juce::String& error)
{
    auto parsed = juce::JSON::parse (jsonText);
    if (! parsed.isObject())
    {
        error = "layout.json is not a JSON object";
        return false;
    }

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
    {
        error = "layout.json root is empty";
        return false;
    }

    if (root->hasProperty ("design_width"))
        designWidth = (float) root->getProperty ("design_width");
    if (root->hasProperty ("design_height"))
        designHeight = (float) root->getProperty ("design_height");

    if (root->hasProperty ("pedal_body_bbox"))
    {
        auto bb = root->getProperty ("pedal_body_bbox");
        if (auto* arr = bb.getArray(); arr != nullptr && arr->size() == 4)
        {
            bodyBounds = { (float) (*arr)[0], (float) (*arr)[1],
                           (float) (*arr)[2] - (float) (*arr)[0],
                           (float) (*arr)[3] - (float) (*arr)[1] };
        }
    }

    std::vector<ControlLayout> loaded;
    const char* groups[] = { "knobs", "toggles", "head_buttons", "footswitches", "leds" };

    for (auto* group : groups)
    {
        auto value = root->getProperty (group);
        if (auto* arr = value.getArray())
        {
            for (const auto& item : *arr)
            {
                if (auto* obj = item.getDynamicObject())
                {
                    ControlLayout c;
                    c.id = obj->getProperty ("id").toString();
                    c.label = obj->getProperty ("label").toString();
                    c.group = group;
                    c.x = (float) obj->getProperty ("x");
                    c.y = (float) obj->getProperty ("y");
                    c.radius = (float) obj->getProperty ("radius");
                    if (c.id.isNotEmpty() && c.radius > 0.0f)
                        loaded.push_back (c);
                }
            }
        }
    }

    if (loaded.empty())
    {
        error = "layout.json contains no controls";
        return false;
    }

    controls = std::move (loaded);
    return true;
}

bool LayoutManager::loadFromFile (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "file does not exist: " + file.getFullPathName();
        return false;
    }
    return loadFromJson (file.loadFileAsString(), error);
}

bool LayoutManager::saveToFile (const juce::File& file, juce::String& error) const
{
    auto parent = file.getParentDirectory();
    if (! parent.exists() && ! parent.createDirectory().wasOk())
    {
        error = "cannot create directory: " + parent.getFullPathName();
        return false;
    }

    if (! file.replaceWithText (toJson()))
    {
        error = "cannot write: " + file.getFullPathName();
        return false;
    }
    return true;
}

juce::String LayoutManager::toJson() const
{
    auto root = new juce::DynamicObject();
    root->setProperty ("schema_version", "1.0");
    root->setProperty ("generated_by", "VolanteClone Debug Layout Mode");
    root->setProperty ("iteration", "1B");
    root->setProperty ("design_width", designWidth);
    root->setProperty ("design_height", designHeight);
    root->setProperty ("source_image", "assets/pedal_bg.png");
    root->setProperty ("coordinate_system", "pixels, origin top-left, x right, y down");

    juce::Array<juce::var> bbox;
    bbox.add (bodyBounds.getX());
    bbox.add (bodyBounds.getY());
    bbox.add (bodyBounds.getRight());
    bbox.add (bodyBounds.getBottom());
    root->setProperty ("pedal_body_bbox", bbox);

    const char* groups[] = { "knobs", "toggles", "head_buttons", "footswitches", "leds" };

    for (auto* group : groups)
    {
        juce::Array<juce::var> arr;
        for (const auto& c : controls)
        {
            if (c.group != group)
                continue;

            auto obj = new juce::DynamicObject();
            obj->setProperty ("id", c.id);
            obj->setProperty ("label", c.label);
            obj->setProperty ("x", c.x);
            obj->setProperty ("y", c.y);
            obj->setProperty ("radius", c.radius);
            arr.add (juce::var (obj));
        }
        root->setProperty (group, arr);
    }

    return juce::JSON::toString (juce::var (root));
}

ControlLayout* LayoutManager::find (juce::StringRef id)
{
    for (auto& c : controls)
        if (c.id == id)
            return &c;
    return nullptr;
}

const ControlLayout* LayoutManager::find (juce::StringRef id) const
{
    for (const auto& c : controls)
        if (c.id == id)
            return &c;
    return nullptr;
}

juce::Rectangle<float> LayoutManager::getSourceCrop (float margin) const noexcept
{
    // Deliberately not clamped: PedalCanvas draws the real image intersection,
    // which preserves the exact 56 px studio air even when the transparent
    // source edge is closer than the margin.
    return bodyBounds.expanded (margin);
}

} // namespace volante

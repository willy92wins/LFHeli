#ifndef SERVER

// What the keys of the pilot do: a list right above the action prompts of the game, drawn
// like them and with the bindings of the player. The key of the auto-hover stays lit while
// the helicopter holds itself.
class LFHeliControls
{
    static const string LAYOUT_LIST = "LFHeliCore/gui/layouts/LFHeliControls.layout";
    static const string LAYOUT_KEY = "LFHeliCore/gui/layouts/LFHeliControlsKey.layout";
    static const string LABELS = "Label0 Label1 Label2 Label3 Label4";
    static const int ROWS = 4;                  // and one more on an armed airframe

    // Units of 1/1080 of the height of the screen, the ones of the exact widgets.
    static const float LIST_W = 320.0;
    static const float ROW_H = 28.0;
    static const float EDGE_X = 12.0;
    static const float EDGE_Y = 6.0;
    static const float KEY = 24.0;              // side of a key with one letter
    static const float KEY_GAP = 3.0;
    static const float KEY_SCALE = 1.2632;      // key_icon against the frame drawn in it
    static const float NAME_CHAR_W = 7.5;       // a longer name: each letter,
    static const float NAME_EDGE = 10.0;        // and what is left around them
    static const float LABEL_GAP = 10.0;
    static const float LABEL_H = 14.0;
    static const float PROMPT_GAP = 4.0;

    // Where the prompts of a seat start and end, for as long as there is none to look at.
    static const float SEAT_LEFT = 0.051;       // of the width of the screen
    static const float SEAT_BOTTOM = 0.703;     // of its height
    static const float LOWER_DELAY_S = 1.0;

    protected static ref LFHeliControls s_Instance;

    protected Widget m_Root;
    protected Widget m_Prompts;
    protected ref array<Widget> m_Keys;
    protected bool m_Shown;
    protected bool m_Armed;
    protected bool m_Hover;
    protected int m_ScreenW;
    protected int m_ScreenH;
    protected float m_Unit;
    protected float m_Height;
    protected float m_Top;                      // upper edge of the prompts that the list stands on
    protected float m_LowerS;
    protected float m_PlacedX;
    protected float m_PlacedY;

    static void Init(Widget hudRoot)
    {
        if (!s_Instance)
            s_Instance = new LFHeliControls(hudRoot);
    }

    static LFHeliControls Get()
    {
        return s_Instance;
    }

    static void Shutdown()
    {
        if (!s_Instance)
            return;
        s_Instance.Release();
        s_Instance = null;
    }

    void LFHeliControls(Widget hudRoot)
    {
        m_Keys = new array<Widget>();
        if (!hudRoot || !GetGame() || !GetGame().GetWorkspace())
            return;
        m_Root = GetGame().GetWorkspace().CreateWidgets(LAYOUT_LIST, hudRoot);
        m_Prompts = hudRoot.FindAnyWidget("ItemActions");
    }

    protected void Release()
    {
        m_Keys.Clear();
        if (m_Root)
            m_Root.Unlink();
        m_Root = null;
        m_Prompts = null;
    }

    // Every frame. Null: nobody flies from this seat, or something else covers the view.
    void Tick(LFHeli_Base heli, float timeslice)
    {
        int left;
        int right;
        int perSide;
        int screenW;
        int screenH;
        bool armed;
        bool hover;

        if (!m_Root)
            return;
        if (!heli)
        {
            if (m_Shown)
                m_Root.Show(false);
            m_Shown = false;
            return;
        }

        armed = heli.LFHeliHudAmmo(left, right, perSide) && perSide > 0;
        hover = heli.LFHeliHudHover();
        GetScreenSize(screenW, screenH);
        if (!m_Shown || armed != m_Armed || screenW != m_ScreenW || screenH != m_ScreenH)
        {
            // Built again every time it comes up: the bindings may have changed in between.
            m_Shown = true;
            m_Armed = armed;
            m_ScreenW = screenW;
            m_ScreenH = screenH;
            m_Root.Show(true);
            Build();
            ShowHover(hover);
        }
        else if (hover != m_Hover)
        {
            ShowHover(hover);
        }
        Dock(timeslice);
    }

    protected void Build()
    {
        TStringArray labels = new TStringArray;
        Widget label;
        float edge;
        float middle;
        int rows;
        int i;

        for (i = 0; i < m_Keys.Count(); i++)
        {
            if (m_Keys.Get(i))
                m_Keys.Get(i).Unlink();
        }
        m_Keys.Clear();

        rows = ROWS;
        if (m_Armed)
            rows = rows + 1;
        m_Unit = m_ScreenH;
        m_Unit = m_Unit / 1080.0;
        m_Height = (ROW_H * rows + 2.0 * EDGE_Y) * m_Unit;
        // Everything is placed with the list in the corner of the screen, and moves with it.
        m_Root.SetScreenSize(LIST_W * m_Unit, m_Height);
        m_Root.SetScreenPos(0, 0);

        edge = AddRow(0, "UALFHeliRecover");
        edge = Math.Max(edge, AddRow(1, "UALFHeliCollectiveUp UALFHeliCollectiveDown"));
        edge = Math.Max(edge, AddRow(2, "UALFHeliCyclicForward UALFHeliCyclicLeft UALFHeliCyclicBackward UALFHeliCyclicRight"));
        edge = Math.Max(edge, AddRow(3, "UALFHeliYawLeft UALFHeliYawRight"));
        if (m_Armed)
            edge = Math.Max(edge, AddRow(4, "UALFHeliShoot"));

        LABELS.Split(" ", labels);
        for (i = 0; i < labels.Count(); i++)
        {
            label = m_Root.FindAnyWidget(labels.Get(i));
            if (!label)
                continue;
            middle = EDGE_Y + ROW_H * (0.5 + i);
            label.SetScreenPos((edge + LABEL_GAP) * m_Unit, (middle - LABEL_H * 0.5) * m_Unit);
            label.Show(i < rows);
        }

        m_Top = -1.0;
        m_LowerS = 0;
        m_PlacedX = -1.0;
        m_PlacedY = -1.0;
    }

    // Keys of one row, from left to right. Returns where the last one ends.
    protected float AddRow(int row, string inputs)
    {
        TStringArray names = new TStringArray;
        float x = EDGE_X;
        int i;

        inputs.Split(" ", names);
        for (i = 0; i < names.Count(); i++)
        {
            if (i > 0)
                x = x + KEY_GAP;
            x = x + AddKey(names.Get(i), x, EDGE_Y + ROW_H * (0.5 + row));
        }
        return x;
    }

    // One key, centred on that height and as wide as its name needs. Returns its width.
    protected float AddKey(string input, float x, float middle)
    {
        Widget key;
        ImageWidget mouse;
        string name;
        string image;
        string part;
        float width;
        int letters;

        width = KEY;
        key = GetGame().GetWorkspace().CreateWidgets(LAYOUT_KEY, m_Root);
        if (!key)
            return width;
        m_Keys.Insert(key);

        name = KeyName(input);
        image = MouseImage(name);
        letters = name.LengthUtf8();
        if (image != "")
        {
            mouse = ImageWidget.Cast(key.FindAnyWidget("KeyMouse"));
            if (mouse)
            {
                mouse.LoadImageFile(0, image);
                mouse.Show(true);
            }
            ShowPart(key, "KeyFrame", false);
        }
        else
        {
            part = "KeyLetter";
            if (letters > 1)
            {
                part = "KeyName";
                width = Math.Max(KEY, NAME_CHAR_W * letters + NAME_EDGE);
            }
            TextWidget text = TextWidget.Cast(key.FindAnyWidget(part));
            if (text)
            {
                text.SetText(name);
                text.Show(true);
            }
        }
        key.SetScreenSize(width * KEY_SCALE * m_Unit, KEY * KEY_SCALE * m_Unit);
        key.SetScreenPos((x - width * (KEY_SCALE - 1.0) * 0.5) * m_Unit, (middle - KEY * KEY_SCALE * 0.5) * m_Unit);
        return width;
    }

    // Name of the key bound to an input. Both Shift keys go by the name that is printed on them.
    protected string KeyName(string input)
    {
        string name;
        string leftShift;
        string rightShift;

        if (!GetUApi() || !GetUApi().GetInputByName(input))
            return "";
        name = InputUtils.GetButtonNameFromInput(input, EUAINPUT_DEVICE_KEYBOARDMOUSE);
        leftShift = Widget.TranslateString("#STR_DIK_LSHIFT");
        rightShift = Widget.TranslateString("#STR_DIK_RSHIFT");
        if (name != "" && (name == leftShift || name == rightShift))
            return "Shift";
        return name;
    }

    // The game draws the buttons of the mouse instead of naming them.
    protected string MouseImage(string name)
    {
        string left;
        string right;
        string middle;

        if (name == "")
            return "";
        left = Widget.TranslateString("#STR_INPUT_DEVICE_MOUSE_0");
        right = Widget.TranslateString("#STR_INPUT_DEVICE_MOUSE_1");
        middle = Widget.TranslateString("#STR_INPUT_DEVICE_MOUSE_2");
        if (name == left)
            return "set:dayz_gui image:left_mouse";
        if (name == right)
            return "set:dayz_gui image:right_mouse";
        if (name == middle)
            return "set:dayz_gui image:middle_mouse";
        return "";
    }

    protected void ShowPart(Widget key, string part, bool show)
    {
        Widget w = key.FindAnyWidget(part);
        if (w)
            w.Show(show);
    }

    protected void ShowHover(bool hover)
    {
        TextWidget label;
        Widget letter;
        Widget name;
        int color;

        m_Hover = hover;
        label = TextWidget.Cast(m_Root.FindAnyWidget("Label0"));
        if (label)
        {
            if (hover)
                label.SetText("#STR_LFHELI_CTRL_HOVER_ON");
            else
                label.SetText("#STR_LFHELI_CTRL_HOVER");
        }
        if (m_Keys.Count() == 0 || !m_Keys.Get(0))
            return;
        color = ARGB(255, 255, 255, 255);
        if (hover)
            color = ARGB(255, 24, 24, 24);
        ShowPart(m_Keys.Get(0), "KeyLit", hover);
        letter = m_Keys.Get(0).FindAnyWidget("KeyLetter");
        if (letter)
            letter.SetColor(color);
        name = m_Keys.Get(0).FindAnyWidget("KeyName");
        if (name)
            name.SetColor(color);
    }

    // The prompts grow upwards from a fixed line, and come and go with every look of the
    // pilot. The list gives way at once and comes back down only after a moment.
    protected void Dock(float timeslice)
    {
        Widget row;
        float x;
        float y;
        float rowX;
        float rowY;

        x = SEAT_LEFT * m_ScreenW;
        y = SEAT_BOTTOM * m_ScreenH;
        if (m_Prompts && m_Prompts.IsVisible())
        {
            row = m_Prompts.GetChildren();
            while (row)
            {
                if (row.IsVisible())
                {
                    row.GetScreenPos(rowX, rowY);
                    if (rowY < y)
                    {
                        x = rowX;
                        y = rowY;
                    }
                }
                row = row.GetSibling();
            }
        }

        if (m_Top < 0 || y <= m_Top)
        {
            m_Top = y;
            m_LowerS = 0;
        }
        else
        {
            m_LowerS = m_LowerS + timeslice;
            if (m_LowerS >= LOWER_DELAY_S)
            {
                m_Top = y;
                m_LowerS = 0;
            }
        }

        y = m_Top - PROMPT_GAP * m_Unit - m_Height;
        if (x == m_PlacedX && y == m_PlacedY)
            return;
        m_PlacedX = x;
        m_PlacedY = y;
        m_Root.SetScreenPos(x, y);
    }
}

#endif

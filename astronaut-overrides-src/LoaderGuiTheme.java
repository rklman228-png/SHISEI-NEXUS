package dev.Astronaut_Reborn.mod.gui.screen.click.dropdown;

import dev.Astronaut_Reborn.api.utils.render.naovg.FontRepository;
import dev.Astronaut_Reborn.api.utils.render.naovg.NVGRenderer;
import dev.Astronaut_Reborn.api.utils.render.naovg.NVGTextRenderer;
import dev.Astronaut_Reborn.mod.gui.utility.HoverUtility;

/**
 * Visual constants shared by the click GUI.  The palette and geometry deliberately
 * mirror the desktop launcher: graphite-to-black surfaces, tiny almost-square
 * radii, thin neutral borders and a single periwinkle accent.
 */
public final class LoaderGuiTheme {
    private LoaderGuiTheme() {}

    public static final int WINDOW_LEFT = 0xF2555961;
    public static final int WINDOW_RIGHT = 0xF3111217;
    public static final int SIDEBAR_TINT = 0x32191C22;
    public static final int SURFACE = 0x5A20232B;
    public static final int SURFACE_HOVER = 0x7A292D36;
    public static final int SURFACE_ACTIVE = 0x70424A5D;
    public static final int STROKE = 0xB05C626D;
    public static final int STROKE_SOFT = 0x70515762;
    public static final int TEXT = 0xFFF5F6F8;
    public static final int TEXT_SECONDARY = 0xFFD3D6DC;
    public static final int TEXT_MUTED = 0xFF969CA7;
    public static final int ACCENT = 0xFF8298FF;
    public static final int ACCENT_DIM = 0x704A5888;

    public static final float WINDOW_RADIUS = 7.0F;
    public static final float CARD_RADIUS = 6.0F;
    public static final float CONTROL_RADIUS = 5.0F;

    public static void panel(float x, float y, float width, float height, float radius, int fill) {
        NVGRenderer.roundedRect(x, y, width, height, radius, fill);
        NVGRenderer.roundedRectOutline(x + 0.5F, y + 0.5F, width - 1.0F, height - 1.0F,
                Math.max(0.0F, radius - 0.5F), 1.0F, STROKE_SOFT);
    }

    public static void card(float x, float y, float width, float height, boolean hovered, boolean active) {
        final int fill = active ? SURFACE_ACTIVE : (hovered ? SURFACE_HOVER : SURFACE);
        NVGRenderer.roundedRect(x, y, width, height, CARD_RADIUS, fill);
        NVGRenderer.roundedRectOutline(x + 0.5F, y + 0.5F, width - 1.0F, height - 1.0F,
                CARD_RADIUS - 0.5F, 1.0F, active ? 0xE08298FF : STROKE_SOFT);
        if (active) {
            NVGRenderer.rect(x + 1.0F, y + 8.0F, 2.0F, Math.max(1.0F, height - 16.0F), ACCENT);
        }
    }

    public static void sidebarItem(float x, float y, float width, float height, boolean hovered, boolean selected) {
        if (selected) {
            NVGRenderer.roundedRect(x, y, width, height, CARD_RADIUS, 0x72444B5B);
            NVGRenderer.rect(x + 11.0F, y + height / 2.0F - 1.5F, 3.0F, 3.0F, ACCENT);
        } else if (hovered) {
            NVGRenderer.roundedRect(x, y, width, height, CARD_RADIUS, 0x402A2E35);
        }
    }

    /** Compact square state control, matching the launcher's outlined buttons. */
    public static void stateBox(float x, float y, boolean enabled, boolean hovered) {
        final float s = 27.0F;
        final int fill = enabled ? 0x30455472 : (hovered ? 0x4A2D313A : 0x3620242B);
        NVGRenderer.roundedRect(x, y, s, s, CONTROL_RADIUS, fill);
        NVGRenderer.roundedRectOutline(x + 0.5F, y + 0.5F, s - 1.0F, s - 1.0F,
                CONTROL_RADIUS - 0.5F, 1.0F, enabled ? ACCENT : STROKE_SOFT);
        NVGRenderer.circle(x + s / 2.0F, y + s / 2.0F, 3.1F,
                enabled ? ACCENT : 0xFF6F7580);
    }

    public static void badge(float x, float y, float width, float height, String text) {
        NVGRenderer.roundedRect(x, y, width, height, CONTROL_RADIUS, 0x30252931);
        NVGRenderer.roundedRectOutline(x + 0.5F, y + 0.5F, width - 1.0F, height - 1.0F,
                CONTROL_RADIUS - 0.5F, 1.0F, STROKE_SOFT);
        NVGTextRenderer font = FontRepository.getDisplayFont("productsans-medium", text);
        float tw = font.getStringWidth(text, 7.2F);
        font.drawString(text, x + (width - tw) / 2.0F, y + 12.0F, 7.2F, TEXT_SECONDARY);
    }

    public static boolean hover(float x, float y, float w, float h, double mx, double my) {
        return HoverUtility.isHovering(x, y, w, h, mx, my);
    }
}

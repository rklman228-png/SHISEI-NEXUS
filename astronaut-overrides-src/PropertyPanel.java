package dev.Astronaut_Reborn.mod.gui.screen.click.panel.property;

import dev.Astronaut_Reborn.api.utils.render.naovg.NVGRenderer;
import dev.Astronaut_Reborn.mod.gui.screen.click.PanelComponent;
import dev.Astronaut_Reborn.mod.gui.screen.click.dropdown.LoaderGuiTheme;
import dev.Astronaut_Reborn.mod.modules.settings.Setting;
import net.minecraft.client.gui.DrawContext;

public abstract class PropertyPanel<T extends Setting> extends PanelComponent {

    private final T property;
    protected final static int DEFAULT_HEIGHT = 20;
    protected boolean lastProperty;

    public PropertyPanel(final T property) {
        this.property = property;
        setHeight(DEFAULT_HEIGHT);
    }

    @Override
    public void render(DrawContext context, int mouseX, int mouseY, float delta) {
        // Settings intentionally look like compact rows from the launcher, not stacked black bars.
        int fill = lastProperty ? 0xA01A1D23 : 0x801A1D23;
        NVGRenderer.roundedRect(x, y + 1.0F, width, height - 2.0F, 4.0F, fill);
        NVGRenderer.roundedRectOutline(x + 0.5F, y + 1.5F, width - 1.0F, height - 3.0F,
                3.5F, 1.0F, 0x463A404B);
        if (!lastProperty) {
            NVGRenderer.line(x + 8.0F, y + height - 0.5F, x + width - 8.0F, y + height - 0.5F,
                    0.75F, 0x323C424D);
        }
    }

    public T getProperty() {
        return property;
    }

    public boolean isHidden() {
        return !property.isVisible();
    }
}

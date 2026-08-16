package dev.Astronaut_Reborn.mod.gui.screen.click.panel;

import dev.Astronaut_Reborn.api.utils.render.naovg.FontRepository;
import dev.Astronaut_Reborn.api.utils.render.naovg.NVGRenderer;
import dev.Astronaut_Reborn.api.utils.render.naovg.NVGTextRenderer;
import dev.Astronaut_Reborn.mod.gui.screen.click.PanelComponent;
import dev.Astronaut_Reborn.mod.gui.screen.click.dropdown.DropdownClickGUI;
import dev.Astronaut_Reborn.mod.gui.screen.click.dropdown.LoaderGuiTheme;
import dev.Astronaut_Reborn.mod.gui.screen.click.panel.property.PropertyProvider;
import dev.Astronaut_Reborn.mod.gui.utility.HoverUtility;
import dev.Astronaut_Reborn.mod.gui.utility.animation.Animation;
import dev.Astronaut_Reborn.mod.gui.utility.animation.Easing;
import dev.Astronaut_Reborn.mod.modules.Module;
import net.minecraft.client.gui.DrawContext;
import net.minecraft.util.Formatting;
import org.lwjgl.glfw.GLFW;

public final class ModulePanel extends PanelComponent {

    private static final float BASE_HEIGHT = 52.0F;

    private final Module module;
    private final Animation hoverAnimation = new Animation(Easing.DECELERATE, 130);
    private final Animation expandAnimation = new Animation(Easing.DECELERATE, 150);
    private final Animation enabledAnimation = new Animation(Easing.DECELERATE, 140);
    private final PropertyProvider propertyProvider;

    private boolean lastModule;
    private boolean expanded;
    private boolean selectingBind;
    private boolean searchMatch = true;

    public ModulePanel(final Module module) {
        this.module = module;
        this.propertyProvider = new PropertyProvider(module.getSettings(), this::isExpandedAnimation, this::isLastModule);
        setHeight(BASE_HEIGHT);
    }

    private boolean isExpandedAnimation() {
        return expanded || expandAnimation.getValue() > 0.001F;
    }

    public boolean isExpanded() {
        return expanded;
    }

    @Override
    public void render(DrawContext context, int mouseX, int mouseY, float delta) {
        if (!searchMatch) return;

        boolean headerHovered = HoverUtility.isHovering(x, y, width, BASE_HEIGHT, mouseX, mouseY);
        hoverAnimation.run(headerHovered ? 1.0F : 0.0F);
        expandAnimation.run(expanded ? 1.0F : 0.0F);
        enabledAnimation.run(module.isOn() ? 1.0F : 0.0F);

        float propertyHeight = propertyProvider.getExtraHeight();
        float animatedPropertyHeight = expandAnimation.getValue() * propertyHeight;
        this.height = BASE_HEIGHT + animatedPropertyHeight;

        boolean active = enabledAnimation.getValue() > 0.01F;
        LoaderGuiTheme.card(x, y, width, height, hoverAnimation.getValue() > 0.08F, active);

        String label = module.getDisplayName();
        FontRepository.getDisplayFont(module.isOn() ? "productsans-bold" : "productsans-medium", label)
                .drawString(label, x + 15.0F, y + 21.0F, 9.0F, LoaderGuiTheme.TEXT);

        String description = module.getDescription();
        if (description == null || description.isBlank()) description = module.getCategory().name() + " module";
        description = trimToWidth(description, width - 76.0F, 6.7F);
        FontRepository.getDisplayFont("productsans-medium", description)
                .drawString(description, x + 15.0F, y + 36.0F, 6.7F, LoaderGuiTheme.TEXT_MUTED);

        float stateX = x + width - 39.0F;
        float stateY = y + 12.5F;
        boolean stateHovered = HoverUtility.isHovering(stateX - 2.0F, stateY - 2.0F, 31.0F, 31.0F, mouseX, mouseY);
        LoaderGuiTheme.stateBox(stateX, stateY, module.isOn(), stateHovered);

        if (propertyProvider.isHasProperties()) {
            String chevron = expanded ? "\ue5ce" : "\ue5cf";
            FontRepository.getFont("materialicons-regular")
                    .drawString(chevron, x + width - 57.0F, y + 30.0F, 8.5F,
                            expanded ? LoaderGuiTheme.ACCENT : LoaderGuiTheme.TEXT_MUTED);
        }

        String keyString = null;
        int bindValue = module.getBindSetting().getValue();
        if (selectingBind) keyString = "[...]";
        else if (DropdownClickGUI.displayingBinds && bindValue != -1) keyString = "[" + module.getBindSetting().getKeyString() + "]";
        if (keyString != null) {
            NVGTextRenderer keyFont = FontRepository.getDisplayFont("productsans-medium", keyString);
            float kw = keyFont.getStringWidth(keyString, 6.2F);
            keyFont.drawString(keyString, x + width - 70.0F - kw, y + 20.0F, 6.2F, LoaderGuiTheme.TEXT_MUTED);
        }

        if (expandAnimation.getValue() > 0.001F) {
            float dividerY = y + BASE_HEIGHT;
            NVGRenderer.line(x + 12.0F, dividerY, x + width - 12.0F, dividerY, 1.0F, 0x50474D56);
            NVGRenderer.scissor(x + 1.0F, dividerY, width - 2.0F, animatedPropertyHeight, () -> {
                propertyProvider.setX(x + 8.0F);
                propertyProvider.setY(dividerY + 4.0F);
                propertyProvider.setWidth(width - 16.0F);
                propertyProvider.render(context, mouseX, mouseY, delta);
            });
            this.height = BASE_HEIGHT + expandAnimation.getValue() * (propertyProvider.getExtraHeight() + 8.0F);
        }
    }

    private String trimToWidth(String text, float maxWidth, float fontSize) {
        if (text == null) return "";
        NVGTextRenderer font = FontRepository.getDisplayFont("productsans-medium", text);
        if (font.getStringWidth(text, fontSize) <= maxWidth) return text;
        String value = text;
        while (value.length() > 3 && font.getStringWidth(value + "…", fontSize) > maxWidth) {
            value = value.substring(0, value.length() - 1);
        }
        return value + "…";
    }

    @Override
    public void mouseClicked(double mouseX, double mouseY, int button) {
        if (!searchMatch) return;

        if (selectingBind) {
            module.getBindSetting().setValue(-button - 2);
            selectingBind = DropdownClickGUI.selectingBind = false;
            return;
        }

        boolean headerHover = HoverUtility.isHovering(x, y, width, BASE_HEIGHT, mouseX, mouseY);
        if (headerHover) {
            switch (button) {
                case 0 -> module.toggle();
                case 1 -> {
                    if (propertyProvider.isHasProperties()) expanded = !expanded;
                }
                case 2 -> selectingBind = DropdownClickGUI.selectingBind = true;
            }
        }
        propertyProvider.mouseClicked(mouseX, mouseY, button);
    }

    @Override
    public void keyPressed(int keyCode, int scanCode, int modifiers) {
        if (!searchMatch) return;
        if (selectingBind) {
            if (keyCode == GLFW.GLFW_KEY_ESCAPE || keyCode == GLFW.GLFW_KEY_DELETE) {
                module.getBindSetting().setValue(-1);
            } else {
                module.getBindSetting().setValue(keyCode);
            }
            selectingBind = DropdownClickGUI.selectingBind = false;
            return;
        }
        propertyProvider.keyPressed(keyCode, scanCode, modifiers);
    }

    @Override
    public void charTyped(char chr, int modifiers) {
        if (searchMatch) propertyProvider.charTyped(chr, modifiers);
    }

    @Override
    public void mouseScrolled(double mouseX, double mouseY, double horizontalAmount, double verticalAmount) {
        if (searchMatch) propertyProvider.mouseScrolled(mouseX, mouseY, horizontalAmount, verticalAmount);
    }

    @Override
    public void mouseReleased(double mouseX, double mouseY, int button) {
        if (searchMatch) propertyProvider.mouseReleased(mouseX, mouseY, button);
    }

    @Override
    public void init() {
        propertyProvider.init();
        hoverAnimation.setValue(0.0F);
        enabledAnimation.setValue(module.isOn() ? 1.0F : 0.0F);
        expandAnimation.setValue(expanded ? 1.0F : 0.0F);
    }

    @Override
    public void close() {
        propertyProvider.close();
        selectingBind = false;
    }

    public float getAddedHeight() {
        return propertyProvider.getExtraHeight();
    }

    public float getVisualHeight() {
        if (!expanded && expandAnimation.getValue() <= 0.001F) return BASE_HEIGHT;
        return BASE_HEIGHT + expandAnimation.getValue() * (propertyProvider.getExtraHeight() + 8.0F);
    }

    public Animation getExpandAnimation() {
        return expandAnimation;
    }

    public void setLastModule(final boolean lastModule) {
        this.lastModule = lastModule;
    }

    public boolean isLastModule() {
        return lastModule;
    }

    public Module getModule() {
        return module;
    }

    public void setSearchMatch(boolean match) {
        this.searchMatch = match;
        if (!match && selectingBind) {
            selectingBind = false;
            DropdownClickGUI.selectingBind = false;
        }
    }

    public boolean isSearchMatch() {
        return searchMatch;
    }
}

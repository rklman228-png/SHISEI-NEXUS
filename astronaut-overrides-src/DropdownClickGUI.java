package dev.Astronaut_Reborn.mod.gui.screen.click.dropdown;

import com.mojang.blaze3d.systems.RenderSystem;
import dev.Astronaut_Reborn.Astronaut_Reborn;
import dev.Astronaut_Reborn.api.utils.render.Render2DUtil;
import dev.Astronaut_Reborn.api.utils.render.naovg.FontRepository;
import dev.Astronaut_Reborn.api.utils.render.naovg.NVGRenderer;
import dev.Astronaut_Reborn.api.utils.render.naovg.NVGTextRenderer;
import dev.Astronaut_Reborn.core.impl.ShaderManager;
import dev.Astronaut_Reborn.mod.gui.screen.click.panel.ModulePanel;
import dev.Astronaut_Reborn.mod.gui.utility.HoverUtility;
import dev.Astronaut_Reborn.mod.gui.utility.Scroller;
import dev.Astronaut_Reborn.mod.modules.Module;
import dev.Astronaut_Reborn.mod.modules.impl.client.ClickGui;
import dev.Astronaut_Reborn.mod.modules.impl.render.ShaderModule;
import net.minecraft.client.gui.DrawContext;
import net.minecraft.client.gui.screen.Screen;
import net.minecraft.text.Text;
import org.lwjgl.glfw.GLFW;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.EnumMap;
import java.util.List;
import java.util.Map;

/**
 * Loader-style click GUI.  The old row of floating category windows is replaced
 * by one fixed desktop-like window with a persistent left navigation rail.
 */
public final class DropdownClickGUI extends Screen {

    public enum Page {
        Modules,
        Config
    }

    public static boolean displayingBinds, selectingBind, typingString;

    private static DropdownClickGUI INSTANCE;

    private final Map<Module.Category, List<ModulePanel>> panels = new EnumMap<>(Module.Category.class);
    private final ConfigPage configPage = new ConfigPage();
    private final Scroller contentScroller = new Scroller();

    private Module.Category selectedCategory = Module.Category.Combat;
    private Page page = Page.Modules;

    private float scale = 1.0F;
    private float windowX;
    private float windowY;
    private float windowW;
    private float windowH;
    private float sidebarW;
    private float contentX;
    private float contentY;
    private float contentW;
    private float contentH;
    private float maxContentOffset;

    public static DropdownClickGUI getInstance() {
        if (INSTANCE == null) {
            INSTANCE = new DropdownClickGUI();
        }
        return INSTANCE;
    }

    public DropdownClickGUI() {
        super(Text.empty());
        rebuildModulePanels();
    }

    private void rebuildModulePanels() {
        panels.clear();
        for (Module.Category category : Module.Category.values()) {
            ArrayList<ModulePanel> list = new ArrayList<>();
            for (Module module : Astronaut_Reborn.MODULE.getModules()) {
                if (module.getCategory() == category) {
                    list.add(new ModulePanel(module));
                }
            }
            list.sort(Comparator.comparing(p -> p.getModule().getName(), String.CASE_INSENSITIVE_ORDER));
            panels.put(category, list);
        }
    }

    @Override
    public void renderBackground(DrawContext context, int mouseX, int mouseY, float deltaTicks) {
    }

    @Override
    public void render(DrawContext context, int mouseX, int mouseY, float delta) {
        RenderSystem.enableBlend();

        if (ClickGui.getInstance().blur.getValue()) {
            float blurRadius = Math.min(36.0F, ClickGui.getInstance().blurRadius.getValueFloat());
            Astronaut_Reborn.BLUR.applyBlur(blurRadius, 0, 0, this.width, this.height);
        }

        if (ShaderModule.INSTANCE.gui.getValue()) {
            renderShaderBackground();
        }

        final boolean frameStarted = NVGRenderer.beginFrame();
        if (!frameStarted && !NVGRenderer.isInitialized()) {
            RenderSystem.disableBlend();
            return;
        }

        displayingBinds = isKeyPressed(GLFW.GLFW_KEY_TAB);
        layout();

        final long vg = NVGRenderer.getContext();
        if (vg != 0L && scale != 1.0F) {
            org.lwjgl.nanovg.NanoVG.nvgSave(vg);
            org.lwjgl.nanovg.NanoVG.nvgTranslate(vg, windowX, windowY);
            org.lwjgl.nanovg.NanoVG.nvgScale(vg, scale, scale);
            org.lwjgl.nanovg.NanoVG.nvgTranslate(vg, -windowX / scale, -windowY / scale);
        }

        int mx = (int) transformMouseX(mouseX);
        int my = (int) transformMouseY(mouseY);

        drawShell(mx, my);
        drawSidebar(mx, my);

        if (page == Page.Modules) {
            drawModules(context, mx, my, delta);
        } else {
            drawConfigPage(context, mx, my, delta);
        }

        if (vg != 0L && scale != 1.0F) {
            org.lwjgl.nanovg.NanoVG.nvgRestore(vg);
        }

        if (frameStarted) {
            NVGRenderer.endFrameAndReset(true);
        }
        RenderSystem.disableBlend();
    }

    private void layout() {
        final float sw = client.getWindow().getScaledWidth();
        final float sh = client.getWindow().getScaledHeight();

        final float desiredW = 860.0F;
        final float desiredH = 500.0F;
        scale = Math.min(1.0F, Math.min((sw - 24.0F) / desiredW, (sh - 24.0F) / desiredH));
        scale = Math.max(0.58F, scale);

        float logicalW = desiredW;
        float logicalH = desiredH;
        float scaledW = logicalW * scale;
        float scaledH = logicalH * scale;

        windowX = (sw - scaledW) / 2.0F / scale;
        windowY = (sh - scaledH) / 2.0F / scale;
        windowW = logicalW;
        windowH = logicalH;
        sidebarW = 178.0F;

        contentX = windowX + sidebarW + 28.0F;
        contentY = windowY + 86.0F;
        contentW = windowW - sidebarW - 48.0F;
        contentH = windowH - 112.0F;
    }

    private void drawShell(int mouseX, int mouseY) {
        // The launcher is one continuous graphite -> near-black surface.
        NVGRenderer.roundedRectShadow(windowX, windowY, windowW, windowH, LoaderGuiTheme.WINDOW_RADIUS,
                LoaderGuiTheme.WINDOW_RIGHT, 14.0F, 0x78000000);
        NVGRenderer.roundedRectGradient(windowX, windowY, windowW, windowH, LoaderGuiTheme.WINDOW_RADIUS,
                LoaderGuiTheme.WINDOW_LEFT, LoaderGuiTheme.WINDOW_RIGHT, 0.0F);
        NVGRenderer.roundedRectOutline(windowX + 0.5F, windowY + 0.5F, windowW - 1.0F, windowH - 1.0F,
                LoaderGuiTheme.WINDOW_RADIUS - 0.5F, 1.0F, 0xA05A606B);

        // Keep the left rail, but let the same launcher gradient show through it.
        NVGRenderer.roundedRectVarying(windowX, windowY, sidebarW, windowH,
                LoaderGuiTheme.WINDOW_RADIUS, 0, 0, LoaderGuiTheme.WINDOW_RADIUS, LoaderGuiTheme.SIDEBAR_TINT);
        NVGRenderer.line(windowX + sidebarW, windowY + 1.0F, windowX + sidebarW, windowY + windowH - 1.0F,
                1.0F, 0x60484E58);

        // Launcher-like top bar: logo, ASTRONAUT, tiny version, close button.
        FontRepository.getDisplayFont("productsans-bold", "A").drawString("A", windowX + 18.0F, windowY + 32.0F, 15.0F, LoaderGuiTheme.ACCENT);
        FontRepository.getDisplayFont("productsans-bold", "ASTRONAUT").drawString("ASTRONAUT", windowX + 43.0F, windowY + 28.5F, 9.2F, LoaderGuiTheme.TEXT);
        FontRepository.getDisplayFont("productsans-medium", Astronaut_Reborn.VERSION)
                .drawString(Astronaut_Reborn.VERSION, windowX + 104.0F, windowY + 28.5F, 6.2F, LoaderGuiTheme.TEXT_MUTED);

        boolean closeHover = HoverUtility.isHovering(windowX + windowW - 32.0F, windowY + 13.0F, 20.0F, 20.0F, mouseX, mouseY);
        FontRepositor²È="24€€€€™±½…Ð½¹Ñ•¹Ñ	½ÑÑ½´€ô5…Ñ ¹µ…à¡±•™ÑelÁt°É¥¡ÑelÁt¤€´½¹Ñ•¹ÑMÉ½±±•È¹•Ñ¹¥µ…Ñ¥½¸ ¤¹•ÑY…±Õ” ¤ì(€€€€€€€µ…á½¹Ñ•¹Ñ=™™Í•Ð€ô5…Ñ ¹µ…à À¸Á°½¹Ñ•¹Ñ	½ÑÑ½´€´‰½ÑÑ½µd¤ì(€€€€€€€½¹Ñ•¹ÑMÉ½±±•È¹½¹MÉ½±°¡µ…á½¹Ñ•¹Ñ=™™Í•Ð¤ì((€€€€€€€€¼¼Õ¹‘•ÉÍÑ…Ñ•™½½Ñ•È°¥‘•¹Ñ¥…°‘•¹Í¥ÑäÑ¼±…Õ¹¡•È(€€€€€€€9YI•¹‘•É•È¹±¥¹”¡½¹Ñ•¹Ñ`°Ý¥¹‘½Ýd€¬Ý¥¹‘½Ý €´€ÌÐ¸Á°Ý¥¹‘½Ý`€¬Ý¥¹‘½Ý\€´€ÈÀ¸Á°(€€€€€€€€€€€€€€€Ý¥¹‘½Ýd€¬Ý¥¹‘½Ý €´€ÌÐ¸Á°€Ä¸Á°€ÁàÔÀÌÔÍÐÐ¤ì(€€€€€€€½¹ÑI•Á½Í¥Ñ½Éä¹•Ñ¥ÍÁ±…å½¹Ð ‰ÁÉ½‘ÕÑÍ…¹Ìµµ•‘¥Õ´ˆ°€‰I¥¡Ð±¥¬„µ½‘Õ±”™½ÈÍ•ÑÑ¥¹Ìˆ¤(€€€€€€€€€€€€€€€€¹‘É…ÝMÑÉ¥¹œ ‰I¥¡Ð±¥¬„µ½‘Õ±”™½ÈÍ•ÑÑ¥¹Ìˆ°½¹Ñ•¹Ñ`°Ý¥¹‘½Ýd€¬Ý¥¹‘½Ý €´€ÄÜ¸Á°€Ü¸Á°1½…‘•ÉÕ¥Q¡•µ”¹QaQ}5UQ¤ì(€€€€€€€½¹ÑI•Á½Í¥Ñ½Éä¹•Ñ¥ÍÁ±…å½¹Ð ‰ÁÉ½‘ÕÑÍ…¹Ìµµ•‘¥Õ´ˆ°€‰Qè‰¥¹‘Ìˆ¤(€€€€€€€€€€€€€€€€¹‘É…ÝMÑÉ¥¹œ ‰Qè‰¥¹‘Ìˆ°Ý¥¹‘½Ý`€¬Ý¥¹‘½Ý\€´€ÜÈ¸Á°Ý¥¹‘½Ýd€¬Ý¥¹‘½Ý €´€ÄÜ¸Á°€Ü¸Á°1½…‘•ÉÕ¥Q¡•µ”¹QaQ}5UQ¤ì(€€€ô((€€€ÁÉ¥Ù…Ñ”Ù½¥‘É…Ý½¹™¥A…”¡É…Ý½¹Ñ•áÐ½¹Ñ•áÐ°¥¹Ðµ½ÕÍ•`°¥¹Ðµ½ÕÍ•d°™±½…Ð‘•±Ñ„¤ì(€€€€€€€½¹ÑI•Á½Í¥Ñ½Éä¹•Ñ¥ÍÁ±…å½¹Ð ‰ÁÉ½‘ÕÑÍ…¹Ìµ‰½±ˆ°€‰½¹™¥Ìˆ¤(€€€€€€€€€€€€€€€€¹‘É…ÝMÑÉ¥¹œ ‰½¹™¥Ìˆ°½¹Ñ•¹Ñ`°Ý¥¹‘½Ýd€¬€ÐÈ¸Á°€Äà¸Á°1½…‘•ÉÕ¥Q¡•µ”¹QaP¤ì(€€€€€€€½¹ÑI•Á½Í¥Ñ½Éä¹•Ñ¥ÍÁ±…å½¹Ð ‰ÁÉ½‘ÕÑÍ…¹Ìµµ•‘¥Õ´ˆ°€‰5…¹…”±½…°ÍÑÉ½¹…ÕÐÁÉ½™¥±•Ìˆ¤(€€€€€€€€€€€€€€€€¹‘É…ÝMÑÉ¥¹œ ‰5…¹…”±½…°ÍÑÉ½¹…ÕÐÁÉ½™¥±•Ìˆ°½¹Ñ•¹Ñ`°Ý¥¹‘½Ýd€¬€Ôä¸Á°€à¸Á°1½…‘•ÉÕ¥Q¡•µ”¹QaQ}5UQ¤ì(€€€€€€€½¹™¥A…”¹Í•Ñ	½Õ¹‘Ì¡½¹Ñ•¹Ñ`°½¹Ñ•¹Ñd°½¹Ñ•¹Ñ\°½¹Ñ•¹Ñ ¤ì(€€€€€€€½¹™¥A…”¹É•¹‘•È¡½¹Ñ•áÐ°µ½ÕÍ•`°µ½ÕÍ•d°‘•±Ñ„¤ì(€€€ô((€€€ÁÉ¥Ù…Ñ”MÑÉ¥¹œ…Ñ•½ÉåMÕ‰Ñ¥Ñ±”¡5½‘Õ±”¹…Ñ•½Éä…Ñ•½Éä¤ì(€€€€€€€É•ÑÕÉ¸ÍÝ¥Ñ €¡…Ñ•½Éä¤ì(€€€€€€€€€€€…Í”½µ‰…Ð€´ø€‰½µ‰…Ð…ÍÍ¥ÍÑ…¹”…¹…ÑÑ…¬‰•¡…Ù¥½ÕÈˆì(€€€€€€€€€€€…Í”5¥ÍŒ€´ø€‰UÑ¥±¥Ñ¥•Ì…¹µ¥Í•±±…¹•½ÕÌ±¥•¹Ð™•…ÑÕÉ•Ìˆì(€€€€€€€€€€€…Í”I•¹‘•È€´ø€‰Y¥ÍÕ…±Ì°½Ù•É±…åÌ…¹Ý½É±É•¹‘•É¥¹œˆì(€€€€€€€€€€€…Í”5½Ù•µ•¹Ð€´ø€‰5½Ù•µ•¹Ð½¹ÑÉ½°…¹ÑÉ…Ù•ÉÍ…°ˆì(€€€€€€€€€€€…Í”A±…å•È€´ø€‰A±…å•È…Ñ¥½¹Ì…¹¥¹Ñ•É…Ñ¥½¸¡•±Á•ÉÌˆì(€€€€€€€€€€€…Í”áÁ±½¥Ð€´ø€‰AÉ½Ñ½½°…¹…µ•Á±…ä•‘”µ…Í”µ½‘Õ±•Ìˆì(€€€€€€€€€€€…Í”!Õ€´ø€‰!•…‘ÌµÕÀ‘¥ÍÁ±…ä•±•µ•¹ÑÌˆì(€€€€€€€€€€€…Í”±¥•¹Ð€´ø€‰ÍÑÉ½¹…ÕÐ¥¹Ñ•É™…”…¹±¥•¹ÐÁÉ•™•É•¹•Ìˆì(€€€€€€€ôì(€€€ô((€€€ÁÉ¥Ù…Ñ”Ù½¥É•¹‘•ÉM¡…‘•É	…­É½Õ¹ ¤ì(€€€€€€€M¡…‘•É5…¹…•È¹M¡…‘•ÈÍ¡…‘•É5½‘”€ôM¡…‘•É5½‘Õ±”¹%9MQ9¹µ½‘”¹•ÑY…±Õ” ¤ì(€€€€€€€™±½…Ð…±Á¡„€ôM¡…‘•É5½‘Õ±”¹%9MQ9¹Õ¥±Á¡„¹•ÑY…±Õ•±½…Ð ¤€¼€ÈÔÔ¸Áì(€€€€€€€ÍÑÉ½¹…ÕÑ}I•‰½É¸¹M!H¹…ÁÁ±åM¡…‘•È  ¤€´ø(€€€€€€€€€€€€€€€I•¹‘•ÈÉUÑ¥°¹‘É…ÝI•Ð¡¹•Ü¹•Ð¹µ¥¹•É…™Ð¹±¥•¹Ð¹ÕÑ¥°¹µ…Ñ ¹5…ÑÉ¥áMÑ…¬ ¤°€À°€À°Ñ¡¥Ì¹Ý¥‘Ñ °Ñ¡¥Ì¹¡•¥¡Ð°(€€€€€€€€€€€€€€€€€€€€€€€©…Ù„¹…ÝÐ¹½±½È¹]!%Q¤°Í¡…‘•É5½‘”°…±Á¡„¤ì(€€€ô((€€€ÁÉ¥Ù…Ñ”‰½½±•…¸¥Í-•åAÉ•ÍÍ•¡¥¹Ð­•å½‘”¤ì(€€€€€€€É•ÑÕÉ¸1\¹±™Ý•Ñ-•ä¡±¥•¹Ð¹•Ñ]¥¹‘½Ü ¤¹•Ñ!…¹‘±” ¤°­•å½‘”¤€ôô1\¹1]}AIMLì(€€€ô((€€€ÁÉ¥Ù…Ñ”‘½Õ‰±”ÑÉ…¹Í™½Éµ5½ÕÍ•`¡‘½Õ‰±”µ½ÕÍ•`¤ì(€€€€€€€É•ÑÕÉ¸µ½ÕÍ•`€¼Í…±”ì(€€€ô((€€€ÁÉ¥Ù…Ñ”‘½Õ‰±”ÑÉ…¹Í™½Éµ5½ÕÍ•d¡‘½Õ‰±”µ½ÕÍ•d¤ì(€€€€€€€É•ÑÕÉ¸µ½ÕÍ•d€¼Í…±”ì(€€€ô((€€€ÁÉ¥Ù…Ñ”‰½½±•…¸±½Í•!½Ù•É•¡‘½Õ‰±”µà°‘½Õ‰±”µä¤ì(€€€€€€€É•ÑÕÉ¸!½Ù•ÉUÑ¥±¥Ñä¹¥Í!½Ù•É¥¹œ¡Ý¥¹‘½Ý`€¬Ý¥¹‘½Ý\€´€ÌÈ¸Á°Ý¥¹‘½Ýd€¬€ÄÌ¸Á°€ÈÀ¸Á°€ÈÀ¸Á°µà°µä¤ì(€€€ô((€€€ÁÉ¥Ù…Ñ”5½‘Õ±”¹…Ñ•½ÉäÍ¥‘•‰…É…Ñ•½ÉåÐ¡‘½Õ‰±”µà°‘½Õ‰±”µä¤ì(€€€€€€€™±½…Ð¥Ñ•µ`€ôÝ¥¹‘½Ý`€¬€ÄÈ¸Áì(€€€€€€€™±½…Ð¥Ñ•µ\€ôÍ¥‘•‰…É\€´€ÈÐ¸Áì(€€€€€€€™±½…Ð¥Ñ•µd€ôÝ¥¹‘½Ýd€¬€ØÐ¸Áì(€€€€€€€™±½…Ð¥Ñ•µ €ô€ÌÀ¸Áì(€€€€€€€™±½…Ð…À€ô€Ð¸Áì(€€€€€€€™½È€¡5½‘Õ±”¹…Ñ•½Éä…Ñ•½Éä€è5½‘Õ±”¹…Ñ•½Éä¹Ù…±Õ•Ì ¤¤ì(€€€€€€€€€€€¥˜€¡!½Ù•ÉUÑ¥±¥Ñä¹¥Í!½Ù•É¥¹œ¡¥Ñ•µ`°¥Ñ•µd°¥Ñ•µ\°¥Ñ•µ °µà°µä¤¤É•ÑÕÉ¸…Ñ•½Éäì(€€€€€€€€€€€¥Ñ•µd€¬ô¥Ñ•µ €¬…Àì(€€€€€€€ô(€€€€€€€É•ÑÕÉ¸¹Õ±°ì(€€€ô((€€€ÁÉ¥Ù…Ñ”‰½½±•…¸½¹™¥M¥‘•‰…É!½Ù•É•¡‘½Õ‰±”µà°‘½Õ‰±”µä¤ì(€€€€€€€™±½…Ð¥Ñ•µd€ôÝ¥¹‘½Ýd€¬€ØÐ¸Á€¬5½‘Õ±”¹…Ñ•½Éä¹Ù…±Õ•Ì ¤¹±•¹Ñ €¨€ÌÐ¸Á€¬€Ô¸Áì(€€€€€€€É•ÑÕÉ¸!½Ù•ÉUÑ¥±¥Ñä¹¥Í!½Ù•É¥¹œ¡Ý¥¹‘½Ý`€¬€ÄÈ¸Á°¥Ñ•µd°Í¥‘•‰…É\€´€ÈÐ¸Á°€ÌÀ¸Á°µà°µä¤ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÕ‰±¥Œ‰½½±•…¸µ½ÕÍ•±¥­•¡‘½Õ‰±”µ½ÕÍ•`°‘½Õ‰±”µ½ÕÍ•d°¥¹Ð‰ÕÑÑ½¸¤ì(€€€€€€€™¥¹…°‘½Õ‰±”µà€ôÑÉ…¹Í™½Éµ5½ÕÍ•`¡µ½ÕÍ•`¤ì(€€€€€€€™¥¹…°‘½Õ‰±”µä€ôÑÉ…¹Í™½Éµ5½ÕÍ•d¡µ½ÕÍ•d¤ì((€€€€€€€¥˜€¡‰ÕÑÑ½¸€ôô€À€˜˜±½Í•!½Ù•É•¡µà°µä¤¤ì(€€€€€€€€€€€±½Í” ¤ì(€€€€€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€€€€€ô((€€€€€€€¥˜€¡‰ÕÑÑ½¸€ôô€À¤ì(€€€€€€€€€€€5½‘Õ±”¹…Ñ•½Éä±¥­•‘…Ñ•½Éä€ôÍ¥‘•‰…É…Ñ•½ÉåÐ¡µà°µä¤ì(€€€€€€€€€€€¥˜€¡±¥­•‘…Ñ•½Éä€„ô¹Õ±°¤ì(€€€€€€€€€€€€€€€Í•±•Ñ•‘…Ñ•½Éä€ô±¥­•‘…Ñ•½Éäì(€€€€€€€€€€€€€€€Á…”€ôA…”¹5½‘Õ±•Ìì(€€€€€€€€€€€€€€€½¹Ñ•¹ÑMÉ½±±•È¹•Ñ¹¥µ…Ñ¥½¸ ¤¹Í•ÑY…±Õ” À¸Á¤ì(€€€€€€€€€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€€€€€€€€€ô(€€€€€€€€€€€¥˜€¡½¹™¥M¥‘•‰…É!½Ù•É•¡µà°µä¤¤ì(€€€€€€€€€€€€€€€Í•ÑA…”¡A…”¹½¹™¥œ¤ì(€€€€€€€€€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€€€€€€€€€ô(€€€€€€€ô((€€€€€€€¥˜€¡Á…”€ôôA…”¹½¹™¥œ¤ì(€€€€€€€€€€€É•ÑÕÉ¸½¹™¥A…”¹µ½ÕÍ•±¥­•¡µà°µä°‰ÕÑÑ½¸¤ì(€€€€€€€ô((€€€€€€€™½È€¡5½‘Õ±•A…¹•°Á…¹•°€èÁ…¹•±Ì¹•Ñ=É•™…Õ±Ð¡Í•±•Ñ•‘…Ñ•½Éä°1¥ÍÐ¹½˜ ¤¤¤ì(€€€€€€€€€€€Á…¹•°¹µ½ÕÍ•±¥­•¡µà°µä°‰ÕÑÑ½¸¤ì(€€€€€€€ô(€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÕ‰±¥Œ‰½½±•…¸µ½ÕÍ•I•±•…Í•¡‘½Õ‰±”µ½ÕÍ•`°‘½Õ‰±”µ½ÕÍ•d°¥¹Ð‰ÕÑÑ½¸¤ì(€€€€€€€™¥¹…°‘½Õ‰±”µà€ôÑÉ…¹Í™½Éµ5½ÕÍ•`¡µ½ÕÍ•`¤ì(€€€€€€€™¥¹…°‘½Õ‰±”µä€ôÑÉ…¹Í™½Éµ5½ÕÍ•d¡µ½ÕÍ•d¤ì(€€€€€€€¥˜€¡Á…”€ôôA…”¹½¹™¥œ¤É•ÑÕÉ¸½¹™¥A…”¹µ½ÕÍ•I•±•…Í•¡µà°µä°‰ÕÑÑ½¸¤ì(€€€€€€€Á…¹•±Ì¹•Ñ=É•™…Õ±Ð¡Í•±•Ñ•‘…Ñ•½Éä°1¥ÍÐ¹½˜ ¤¤¹™½É… ¡À€´øÀ¹µ½ÕÍ•I•±•…Í•¡µà°µä°‰ÕÑÑ½¸¤¤ì(€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÕ‰±¥Œ‰½½±•…¸µ½ÕÍ•MÉ½±±•¡‘½Õ‰±”µ½ÕÍ•`°‘½Õ‰±”µ½ÕÍ•d°‘½Õ‰±”¡½É¥é½¹Ñ…±µ½Õ¹Ð°‘½Õ‰±”Ù•ÉÑ¥…±µ½Õ¹Ð¤ì(€€€€€€€™¥¹…°‘½Õ‰±”µà€ôÑÉ…¹Í™½Éµ5½ÕÍ•`¡µ½ÕÍ•`¤ì(€€€€€€€™¥¹…°‘½Õ‰±”µä€ôÑÉ…¹Í™½Éµ5½ÕÍ•d¡µ½ÕÍ•d¤ì(€€€€€€€¥˜€¡Á…”€ôôA…”¹½¹™¥œ¤É•ÑÕÉ¸½¹™¥A…”¹µ½ÕÍ•MÉ½±±•¡µà°µä°Ù•ÉÑ¥…±µ½Õ¹Ð¤ì(€€€€€€€¥˜€¡!½Ù•ÉUÑ¥±¥Ñä¹¥Í!½Ù•É¥¹œ¡½¹Ñ•¹Ñ`°½¹Ñ•¹Ñd°½¹Ñ•¹Ñ\°½¹Ñ•¹Ñ °µà°µä¤¤ì(€€€€€€€€€€€½¹Ñ•¹ÑMÉ½±±•È¹…‘‘MÉ½±°¡Ù•ÉÑ¥…±µ½Õ¹Ð°µ…á½¹Ñ•¹Ñ=™™Í•Ð¤ì(€€€€€€€ô(€€€€€€€Á…¹•±Ì¹•Ñ=É•™…Õ±Ð¡Í•±•Ñ•‘…Ñ•½Éä°1¥ÍÐ¹½˜ ¤¤¹™½É… ¡À€´øÀ¹µ½ÕÍ•MÉ½±±•¡µà°µä°¡½É¥é½¹Ñ…±µ½Õ¹Ð°Ù•ÉÑ¥…±µ½Õ¹Ð¤¤ì(€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÕ‰±¥Œ‰½½±•…¸­•åAÉ•ÍÍ•¡¥¹Ð­•å½‘”°¥¹ÐÍ…¹½‘”°¥¹Ðµ½‘¥™¥•ÉÌ¤ì(€€€€€€€¥˜€¡Á…”€ôôA…”¹½¹™¥œ€˜˜½¹™¥A…”¹­•åAÉ•ÍÍ•¡­•å½‘”°Í…¹½‘”°µ½‘¥™¥•ÉÌ¤¤É•ÑÕÉ¸ÑÉÕ”ì(€€€€€€€ÍÕÁ•È¹­•åAÉ•ÍÍ•¡­•å½‘”°Í…¹½‘”°µ½‘¥™¥•ÉÌ¤ì(€€€€€€€¥˜€¡Á…”€ôôA…”¹5½‘Õ±•Ì¤ì(€€€€€€€€€€€Á…¹•±Ì¹•Ñ=É•™…Õ±Ð¡Í•±•Ñ•‘…Ñ•½Éä°1¥ÍÐ¹½˜ ¤¤¹™½É… ¡À€´øÀ¹­•åAÉ•ÍÍ•¡­•å½‘”°Í…¹½‘”°µ½‘¥™¥•ÉÌ¤¤ì(€€€€€€€ô(€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÕ‰±¥Œ‰½½±•…¸¡…ÉQåÁ•¡¡…È¡È°¥¹Ðµ½‘¥™¥•ÉÌ¤ì(€€€€€€€¥˜€¡Á…”€ôôA…”¹½¹™¥œ¤É•ÑÕÉ¸½¹™¥A…”¹¡…ÉQåÁ•¡¡È°µ½‘¥™¥•ÉÌ¤ì(€€€€€€€Á…¹•±Ì¹•Ñ=É•™…Õ±Ð¡Í•±•Ñ•‘…Ñ•½Éä°1¥ÍÐ¹½˜ ¤¤¹™½É… ¡À€´øÀ¹¡…ÉQåÁ•¡¡È°µ½‘¥™¥•ÉÌ¤¤ì(€€€€€€€É•ÑÕÉ¸ÑÉÕ”ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÉ½Ñ•Ñ•Ù½¥¥¹¥Ð ¤ì(€€€€€€€¥˜€¡Á…¹•±Ì¹¥ÍµÁÑä ¤¤É•‰Õ¥±‘5½‘Õ±•A…¹•±Ì ¤ì(€€€€€€€Á…¹•±Ì¹Ù…±Õ•Ì ¤¹™½É… ¡±¥ÍÐ€´ø±¥ÍÐ¹™½É… ¡5½‘Õ±•A…¹•°èé¥¹¥Ð¤¤ì(€€€€€€€½¹™¥A…”¹¥¹¥Ð ¤ì(€€€€€€€½¹Ñ•¹ÑMÉ½±±•È¹•Ñ¹¥µ…Ñ¥½¸ ¤¹Í•ÑY…±Õ” À¸Á¤ì(€€€€€€€Í•±•Ñ¥¹	¥¹€ô™…±Í”ì(€€€€€€€ÑåÁ¥¹MÑÉ¥¹œ€ô™…±Í”ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÕ‰±¥ŒÙ½¥±½Í” ¤ì(€€€€€€€¥˜€¡Í•±•Ñ¥¹	¥¹¤É•ÑÕÉ¸ì(€€€€€€€ÑåÁ¥¹MÑÉ¥¹œ€ô™…±Í”ì(€€€€€€€Á…¹•±Ì¹Ù…±Õ•Ì ¤¹™½É… ¡±¥ÍÐ€´ø±¥ÍÐ¹™½É… ¡5½‘Õ±•A…¹•°èé±½Í”¤¤ì(€€€€€€€½¹™¥A…”¹±½Í” ¤ì(€€€€€€€¥˜€¡±¥•¹Ð€„ô¹Õ±°¤±¥•¹Ð¹Í•ÑMÉ••¸¡¹Õ±°¤ì(€€€ô((€€€=Ù•ÉÉ¥‘”(€€€ÁÕ‰±¥Œ‰½½±•…¸Í¡½Õ±‘A…ÕÍ” ¤ì(€€€€€€€É•ÑÕÉ¸™…±Í”ì(€€€ô((€€€ÁÕ‰±¥ŒA…”•ÑA…” ¤ì(€€€€€€€É•ÑÕÉ¸Á…”ì(€€€ô((€€€ÁÕ‰±¥ŒÙ½¥Í•ÑA…”¡A…”Á…”¤ì(€€€€€€€Ñ¡¥Ì¹Á…”€ôÁ…”ì(€€€€€€€¥˜€¡Á…”€ôôA…”¹½¹™¥œ¤½¹™¥A…”¹É•™É•Í¡…É‘Ì ¤ì(€€€ô)ô(
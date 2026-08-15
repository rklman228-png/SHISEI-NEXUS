import SwiftUI

struct StartView: View {
    @EnvironmentObject private var game: GameState
    @State private var showSettings = false

    var body: some View {
        GeometryReader { geo in
            HStack(spacing: 0) {
                VStack(alignment: .leading, spacing: 22) {
                    Spacer()
                    HStack(spacing: 8) {
                        Circle().fill(ForgePalette.acid).frame(width: 7, height: 7).shadow(color: ForgePalette.acid, radius: 8)
                        Text("QWENFOR / GARAGE BUILD 01").font(.system(size: 9, weight: .black, design: .monospaced)).tracking(1.5).foregroundStyle(ForgePalette.muted)
                    }
                    VStack(alignment: .leading, spacing: 0) {
                        Text("UNDER").font(.system(size: min(66, geo.size.height * 0.13), weight: .black, design: .rounded)).tracking(-3)
                        Text("FORGE").font(.system(size: min(66, geo.size.height * 0.13), weight: .black, design: .rounded)).tracking(-3).foregroundStyle(ForgePalette.acid)
                    }
                    Text("Подпольная мастерская. Никаких таймеров ожидания — только разбор, материалы, сборка, тесты и заказы.")
                        .font(.system(size: 13, weight: .medium)).foregroundStyle(ForgePalette.muted).frame(maxWidth: 430, alignment: .leading)
                    VStack(spacing: 9) {
                        ForgeButton(title: game.hasSave ? "Новая смена" : "Начать смену", subtitle: "Обучение встроено в первые заказы", icon: "bolt.fill", accent: ForgePalette.acid) { game.newGame() }
                        if game.hasSave {
                            ForgeButton(title: "Продолжить", subtitle: "Локальное автосохранение", icon: "arrow.counterclockwise", accent: ForgePalette.cyan) { game.continueGame() }
                        }
                        ForgeButton(title: "Настройки", subtitle: "Подсказки и интерфейс", icon: "slider.horizontal.3", accent: ForgePalette.amber) { showSettings = true }
                    }.frame(maxWidth: 390)
                    Spacer()
                }
                .padding(.horizontal, 44)
                .frame(width: geo.size.width * 0.52, alignment: .leading)

                ZStack {
                    Rectangle().fill(LinearGradient(colors: [.clear, ForgePalette.panel.opacity(0.85)], startPoint: .leading, endPoint: .trailing))
                    DeviceArt(kind: .ghostDial).padding(45)
                    VStack { Spacer(); HStack { Spacer(); Text("VECTOR DEVICE SYSTEM").font(.system(size: 8, weight: .black, design: .monospaced)).tracking(1.2).foregroundStyle(ForgePalette.muted).padding(28) } }
                }
            }
        }
        .sheet(isPresented: $showSettings) { SettingsView().environmentObject(game).presentationDetents([.medium]) }
    }
}

struct SettingsView: View {
    @EnvironmentObject private var game: GameState
    var body: some View {
        ZStack {
            ForgeBackground()
            VStack(alignment: .leading, spacing: 18) {
                SectionTitle(kicker: "SYSTEM", title: "Настройки", detail: "Помощь объясняет игровые рецепты и интерфейс, но не тормозит прогресс.")
                Toggle(isOn: $game.assistMode) {
                    VStack(alignment: .leading, spacing: 3) {
                        Text("Режим помощи").font(.headline)
                        Text("Показывать следующую кнопку, требования рецепта и страховочный учебный набор.").font(.caption).foregroundStyle(ForgePalette.muted)
                    }
                }.tint(ForgePalette.acid).onChange(of: game.assistMode) { _, _ in game.save() }
                Spacer()
            }.padding(28)
        }
    }
}

struct GameShellView: View {
    @EnvironmentObject private var game: GameState

    var body: some View {
        GeometryReader { geo in
            VStack(spacing: 10) {
                topBar
                HStack(spacing: 10) {
                    navigation.frame(width: min(170, geo.size.width * 0.16))
                    Group {
                        switch game.section {
                        case .workshop: WorkshopView()
                        case .orders: OrdersView()
                        case .market: MarketView()
                        case .locker: LockerView()
                        }
                    }
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    objective.frame(width: min(285, geo.size.width * 0.26))
                }
            }
            .padding(12)
        }
        .overlay(alignment: .top) {
            if let toast = game.toast {
                Text(toast).font(.system(size: 10, weight: .black, design: .monospaced)).tracking(0.8)
                    .padding(.horizontal, 16).padding(.vertical, 10)
                    .background(Color.black.opacity(0.92), in: Capsule()).overlay(Capsule().stroke(ForgePalette.acid.opacity(0.35)))
                    .padding(.top, 10).transition(.move(edge: .top).combined(with: .opacity))
            }
        }
        .animation(.spring(response: 0.3), value: game.toast)
    }

    private var topBar: some View {
        HStack(spacing: 8) {
            HStack(spacing: 7) {
                Circle().fill(ForgePalette.acid).frame(width: 6, height: 6)
                Text("UNDERFORGE").font(.system(size: 12, weight: .black, design: .rounded)).tracking(1.2)
                Text("// \(game.shiftClock)").font(.system(size: 10, weight: .bold, design: .monospaced)).foregroundStyle(ForgePalette.muted)
            }
            Spacer()
            StatPill(icon: "eurosign", value: "\(game.credits)", label: "касса", tint: ForgePalette.acid)
            StatPill(icon: "star.fill", value: "\(game.reputation)", label: "репутация", tint: ForgePalette.amber)
            StatPill(icon: "waveform.path.ecg", value: "\(game.heat)%", label: "шум", tint: game.heat > 55 ? ForgePalette.red : ForgePalette.cyan)
            Button { game.leaveToMenu() } label: { Image(systemName: "rectangle.portrait.and.arrow.right").padding(10).background(ForgePalette.panel, in: RoundedRectangle(cornerRadius: 10)) }.buttonStyle(.plain)
        }
        .padding(.horizontal, 10).frame(height: 46)
        .background(ForgePalette.panel.opacity(0.92), in: RoundedRectangle(cornerRadius: 15)).overlay(RoundedRectangle(cornerRadius: 15).stroke(ForgePalette.line))
    }

    private var navigation: some View {
        VStack(spacing: 7) {
            ForEach(GameSection.allCases) { item in
                Button { game.section = item } label: {
                    HStack(spacing: 9) {
                        Image(systemName: item.icon).frame(width: 20)
                        Text(item.rawValue).font(.system(size: 11, weight: .bold))
                        Spacer()
                    }
                    .foregroundStyle(game.section == item ? ForgePalette.ink : ForgePalette.muted)
                    .padding(.horizontal, 11).padding(.vertical, 11)
                    .background(game.section == item ? ForgePalette.raised : Color.clear, in: RoundedRectangle(cornerRadius: 11))
                    .overlay(RoundedRectangle(cornerRadius: 11).stroke(game.section == item ? ForgePalette.acid.opacity(0.2) : Color.clear))
                }.buttonStyle(.plain)
            }
            Spacer()
            VStack(alignment: .leading, spacing: 7) {
                Text("ВЕРСТАК").font(.system(size: 8, weight: .black)).tracking(1).foregroundStyle(ForgePalette.muted)
                HStack { Text("LVL \(game.benchLevel)").font(.system(size: 17, weight: .black, design: .monospaced)); Spacer(); Circle().fill(game.benchOnline ? ForgePalette.acid : ForgePalette.red).frame(width: 7) }
                Text(game.benchOnline ? "СТЕНД В СЕТИ" : "НУЖНА КАЛИБРОВКА").font(.system(size: 7, weight: .bold, design: .monospaced)).foregroundStyle(ForgePalette.muted)
            }.padding(10).background(ForgePalette.raised.opacity(0.55), in: RoundedRectangle(cornerRadius: 12))
        }
        .padding(10).background(ForgePalette.panel.opacity(0.92), in: RoundedRectangle(cornerRadius: 16)).overlay(RoundedRectangle(cornerRadius: 16).stroke(ForgePalette.line))
    }

    private var objective: some View {
        VStack(alignment: .leading, spacing: 10) {
            if let step = game.currentTutorial {
                Text("ТЕКУЩАЯ ЦЕЛЬ // \(step.id + 1)/\(tutorialSteps.count)").font(.system(size: 8, weight: .black, design: .monospaced)).tracking(1).foregroundStyle(ForgePalette.acid)
                Text(step.title).font(.system(size: 19, weight: .black, design: .rounded))
                Text(step.body).font(.system(size: 10, weight: .medium)).foregroundStyle(ForgePalette.muted)
                ProgressView(value: Double(game.tutorialProgress), total: Double(step.goal)).tint(ForgePalette.acid)
                HStack { Text("\(game.tutorialProgress)/\(step.goal)").font(.system(size: 9, weight: .black, design: .monospaced)); Spacer(); Text("БЕЗ ОЖИДАНИЯ").font(.system(size: 7, weight: .black)).foregroundStyle(ForgePalette.acid) }
                if game.assistMode {
                    HStack(alignment: .top, spacing: 7) { Image(systemName: "lightbulb.fill").foregroundStyle(ForgePalette.amber); Text(step.hint).font(.system(size: 9, weight: .bold)).foregroundStyle(ForgePalette.ink) }
                        .padding(10).background(ForgePalette.amber.opacity(0.08), in: RoundedRectangle(cornerRadius: 10))
                }
            } else {
                Text("СВОБОДНАЯ СМЕНА").font(.system(size: 8, weight: .black, design: .monospaced)).tracking(1).foregroundStyle(ForgePalette.acid)
                Text("Мастерская твоя").font(.system(size: 19, weight: .black, design: .rounded))
                Text("Обучение закончено. Заказы, рынок и производство продолжают работать без таймеров.").font(.system(size: 10)).foregroundStyle(ForgePalette.muted)
            }
            Divider().overlay(ForgePalette.line)
            Text("ЖУРНАЛ").font(.system(size: 8, weight: .black)).tracking(1).foregroundStyle(ForgePalette.muted)
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 8) {
                    ForEach(game.feed.indices, id: \.self) { index in Text(game.feed[index]).font(.system(size: 8, weight: .medium, design: .monospaced)).foregroundStyle(ForgePalette.muted).frame(maxWidth: .infinity, alignment: .leading) }
                }
            }
            Spacer(minLength: 0)
        }
        .padding(13).background(ForgePalette.panel.opacity(0.92), in: RoundedRectangle(cornerRadius: 16)).overlay(RoundedRectangle(cornerRadius: 16).stroke(ForgePalette.line))
    }
}

struct WorkshopView: View {
    @EnvironmentObject private var game: GameState

    var body: some View {
        VStack(spacing: 10) {
            HStack(spacing: 10) {
                Panel {
                    VStack(alignment: .leading, spacing: 10) {
                        SectionTitle(kicker: "SCRAP BAY", title: "Разбор", detail: "Сырьё → материалы. Каждое действие происходит сразу.")
                        HStack { StatPill(icon: "shippingbox", value: "\(game.unsortedScrap)", label: "несортировано"); Spacer() }
                        ForgeButton(title: "Осмотреть завал", subtitle: game.inspected ? "Уже осмотрено" : "Открывает первую партию", icon: "eye.fill", accent: ForgePalette.cyan, disabled: game.inspected) { game.inspectPile() }
                        ForgeButton(title: "Разобрать", subtitle: "+2 партии, 2 мин игрового времени", icon: "hammer.fill", accent: ForgePalette.amber) { game.salvage() }
                        ForgeButton(title: "Сортировать", subtitle: "Партия → пригодные материалы", icon: "square.grid.2x2.fill", accent: ForgePalette.acid, disabled: game.unsortedScrap == 0) { game.sortScrap() }
                        if !game.benchOnline { ForgeButton(title: "Калибровать верстак", subtitle: "Разблокирует сборку", icon: "power", accent: ForgePalette.red) { game.calibrateBench() } }
                        else { ForgeButton(title: "Улучшить верстак", subtitle: game.benchLevel < 3 ? "€\(game.benchLevel == 1 ? 90 : 180) · открыть новые схемы" : "Максимальный уровень", icon: "arrow.up.square.fill", accent: ForgePalette.cyan, disabled: game.benchLevel >= 3) { game.upgradeBench() } }
                    }
                }.frame(maxWidth: 310)

                Panel {
                    VStack(spacing: 5) {
                        HStack { VStack(alignment: .leading, spacing: 3) { Text(game.selectedDevice.title).font(.system(size: 20, weight: .black, design: .rounded)); Text(game.selectedDevice.subtitle).font(.system(size: 9, weight: .semibold)).foregroundStyle(ForgePalette.muted) }; Spacer(); Text("LVL \(game.selectedDevice.requiredBench)").font(.system(size: 9, weight: .black, design: .monospaced)).foregroundStyle(ForgePalette.acid) }
                        DeviceArt(kind: game.selectedDevice).padding(.horizontal, 20)
                        HStack(spacing: 5) { ForEach(MaterialType.allCases.filter { game.selectedDevice.requirements[$0] != nil }) { mat in MaterialChip(material: mat, count: game.count(mat), needed: game.selectedDevice.requirements[mat]) } }
                        ForgeButton(title: "Собрать \(game.selectedDevice.title)", subtitle: "\(game.selectedDevice.buildMinutes) мин · ручная сборка", icon: "wrench.adjustable.fill", accent: ForgePalette.acid, disabled: !game.canCraft(game.selectedDevice)) { game.craft(game.selectedDevice) }
                    }
                }
            }
            Panel {
                ScrollView(.horizontal, showsIndicators: false) {
                    HStack(spacing: 8) {
                        ForEach(DeviceKind.allCases) { kind in
                            Button { game.selectedDevice = kind } label: {
                                VStack(alignment: .leading, spacing: 5) {
                                    DeviceArt(kind: kind, compact: true).frame(width: 120, height: 66)
                                    Text(kind.title).font(.system(size: 9, weight: .black, design: .rounded)).foregroundStyle(ForgePalette.ink)
                                    Text("LVL \(kind.requiredBench)").font(.system(size: 7, weight: .bold, design: .monospaced)).foregroundStyle(game.benchLevel >= kind.requiredBench ? ForgePalette.acid : ForgePalette.red)
                                }
                                .padding(8).frame(width: 136, alignment: .leading)
                                .background(game.selectedDevice == kind ? ForgePalette.raised : Color.clear, in: RoundedRectangle(cornerRadius: 12))
                                .overlay(RoundedRectangle(cornerRadius: 12).stroke(game.selectedDevice == kind ? ForgePalette.acid.opacity(0.3) : ForgePalette.line))
                            }.buttonStyle(.plain)
                        }
                    }
                }
            }.frame(height: 120)
        }
    }
}

struct OrdersView: View {
    @EnvironmentObject private var game: GameState
    var body: some View {
        VStack(spacing: 10) {
            HStack { SectionTitle(kicker: "LIVE BOARD", title: "Заказы", detail: "Сдал карточку — новая появляется сразу. Никаких таймеров."); Spacer(); StatPill(icon: "checkmark.seal.fill", value: "\(game.totalDelivered)", label: "выполнено", tint: ForgePalette.acid) }
            ScrollView {
                LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 10) {
                    ForEach(game.orders) { order in
                        Panel {
                            VStack(alignment: .leading, spacing: 9) {
                                HStack { Text("#\(String(format: "%03d", order.id))").font(.system(size: 8, weight: .black, design: .monospaced)).foregroundStyle(ForgePalette.muted); if order.urgent { Text("СРОЧНО").font(.system(size: 7, weight: .black)).foregroundStyle(ForgePalette.red).padding(.horizontal, 6).padding(.vertical, 3).background(ForgePalette.red.opacity(0.1), in: Capsule()) }; Spacer(); Text("€\(order.reward)").font(.system(size: 16, weight: .black, design: .monospaced)).foregroundStyle(ForgePalette.acid) }
                                HStack(spacing: 9) { DeviceArt(kind: order.device, compact: true).frame(width: 92, height: 58); VStack(alignment: .leading, spacing: 3) { Text(order.device.title).font(.system(size: 12, weight: .black)); Text(order.client).font(.system(size: 9, weight: .bold)).foregroundStyle(ForgePalette.muted); Text(order.note).font(.system(size: 8)).foregroundStyle(ForgePalette.muted) }; Spacer() }
                                ForgeButton(title: "Сдать", subtitle: "Проверено: \(game.testedCount(order.device))", icon: "checkmark.circle.fill", accent: order.urgent ? ForgePalette.red : ForgePalette.acid, disabled: game.testedCount(order.device) == 0) { game.deliver(order) }
                            }
                        }
                    }
                }
            }
        }.padding(3)
    }
}

struct MarketView: View {
    @EnvironmentObject private var game: GameState
    var body: some View {
        VStack(spacing: 10) {
            HStack { SectionTitle(kicker: "NIGHT MARKET", title: "Материалы", detail: "Покупки мгновенные. Рынок нужен, чтобы не упираться в случайный дроп."); Spacer(); StatPill(icon: "eurosign", value: "\(game.credits)", label: "доступно", tint: ForgePalette.acid) }
            LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible()), GridItem(.flexible())], spacing: 9) {
                ForEach(MaterialType.allCases) { material in
                    Panel {
                        VStack(alignment: .leading, spacing: 8) {
                            HStack { Image(systemName: material.symbol).font(.title3).foregroundStyle(ForgePalette.cyan); Spacer(); Text("×\(game.count(material))").font(.system(size: 13, weight: .black, design: .monospaced)) }
                            Text(material.rawValue).font(.system(size: 12, weight: .black))
                            ForgeButton(title: "€\(material.unitPrice)", subtitle: "+1 в шкаф", icon: "plus", accent: ForgePalette.acid, disabled: game.credits < material.unitPrice) { game.buy(material) }
                        }
                    }
                }
            }
            ForgeButton(title: "Складской лот · €45", subtitle: "По 1–2 единицы каждого материала", icon: "shippingbox.fill", accent: ForgePalette.amber, disabled: game.credits < 45) { game.buyCrate() }
            Spacer()
        }.padding(3)
    }
}

struct LockerView: View {
    @EnvironmentObject private var game: GameState
    var body: some View {
        VStack(spacing: 10) {
            HStack { SectionTitle(kicker: "LOCKER", title: "Готовые устройства", detail: "Сборка и тест разделены: непроверенный прибор нельзя отдать клиенту."); Spacer(); StatPill(icon: "hammer.fill", value: "\(game.totalBuilt)", label: "собрано", tint: ForgePalette.amber) }
            ScrollView {
                LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())], spacing: 10) {
                    ForEach(DeviceKind.allCases) { kind in
                        Panel {
                            HStack(spacing: 12) {
                                DeviceArt(kind: kind, compact: true).frame(width: 125, height: 78)
                                VStack(alignment: .leading, spacing: 5) {
                                    Text(kind.title).font(.system(size: 12, weight: .black))
                                    Text("Собрано: \(game.deviceCount(kind))").font(.system(size: 9, weight: .bold)).foregroundStyle(ForgePalette.muted)
                                    Text("Проверено: \(game.testedCount(kind))").font(.system(size: 9, weight: .bold)).foregroundStyle(ForgePalette.acid)
                                    ForgeButton(title: "Тест", subtitle: "2 мин", icon: "waveform.path.ecg", accent: ForgePalette.cyan, disabled: game.deviceCount(kind) <= game.testedCount(kind)) { game.test(kind) }
                                }
                                Spacer()
                            }
                        }
                    }
                }
            }
        }.padding(3)
    }
}

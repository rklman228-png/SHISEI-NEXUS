import SwiftUI
import Foundation

// MARK: - Catalog

enum MaterialType: String, CaseIterable, Codable, Identifiable {
    case alloy = "Сплав"
    case circuit = "Плата"
    case polymer = "Полимер"
    case optics = "Оптика"
    case coil = "Катушка"
    case cable = "Кабель"

    var id: String { rawValue }
    var symbol: String {
        switch self {
        case .alloy: return "hexagon.fill"
        case .circuit: return "cpu.fill"
        case .polymer: return "square.3.layers.3d"
        case .optics: return "circle.hexagongrid.fill"
        case .coil: return "hurricane"
        case .cable: return "cable.connector"
        }
    }

    var unitPrice: Int {
        switch self {
        case .alloy: return 7
        case .circuit: return 11
        case .polymer: return 5
        case .optics: return 14
        case .coil: return 9
        case .cable: return 6
        }
    }
}

enum DeviceKind: String, CaseIterable, Codable, Identifiable {
    case relay7 = "relay7"
    case courier = "courier"
    case ghostDial = "ghostDial"
    case nightglass = "nightglass"
    case patchbox = "patchbox"
    case coldcell = "coldcell"

    var id: String { rawValue }
    var title: String {
        switch self {
        case .relay7: return "RELAY-7"
        case .courier: return "COURIER / 2"
        case .ghostDial: return "GHOST DIAL"
        case .nightglass: return "NIGHTGLASS"
        case .patchbox: return "PATCHBOX N4"
        case .coldcell: return "COLDCELL"
        }
    }

    var subtitle: String {
        switch self {
        case .relay7: return "Компактный релейный модуль"
        case .courier: return "Автономный курьерский маяк"
        case .ghostDial: return "Аналоговый контрольный блок"
        case .nightglass: return "Оптический диагностический модуль"
        case .patchbox: return "Полевой коммутационный узел"
        case .coldcell: return "Стабилизированный энергоблок"
        }
    }

    var requirements: [MaterialType: Int] {
        switch self {
        case .relay7: return [.alloy: 2, .circuit: 1, .cable: 1]
        case .courier: return [.polymer: 2, .circuit: 2, .coil: 1, .cable: 1]
        case .ghostDial: return [.alloy: 2, .circuit: 2, .coil: 2, .optics: 1]
        case .nightglass: return [.polymer: 2, .optics: 2, .circuit: 2, .cable: 1]
        case .patchbox: return [.alloy: 3, .circuit: 2, .cable: 3]
        case .coldcell: return [.alloy: 3, .coil: 3, .polymer: 2, .cable: 1]
        }
    }

    var requiredBench: Int {
        switch self {
        case .relay7, .courier: return 1
        case .ghostDial, .patchbox: return 2
        case .nightglass, .coldcell: return 3
        }
    }

    var buildMinutes: Int {
        switch self {
        case .relay7: return 3
        case .courier: return 4
        case .ghostDial: return 5
        case .nightglass: return 6
        case .patchbox: return 5
        case .coldcell: return 6
        }
    }

    var baseValue: Int {
        switch self {
        case .relay7: return 62
        case .courier: return 94
        case .ghostDial: return 138
        case .nightglass: return 176
        case .patchbox: return 154
        case .coldcell: return 198
        }
    }
}

struct Order: Identifiable, Codable, Equatable {
    let id: Int
    let client: String
    let device: DeviceKind
    let reward: Int
    let urgent: Bool
    let note: String
}

enum GameSection: String, CaseIterable, Identifiable {
    case workshop = "Мастерская"
    case orders = "Заказы"
    case market = "Рынок"
    case locker = "Шкаф"

    var id: String { rawValue }
    var icon: String {
        switch self {
        case .workshop: return "wrench.and.screwdriver.fill"
        case .orders: return "list.clipboard.fill"
        case .market: return "shippingbox.fill"
        case .locker: return "archivebox.fill"
        }
    }
}

enum GameEvent {
    case inspect, salvage, sort, calibrate, craft(DeviceKind), test(DeviceKind), deliver(Bool), buy, upgrade, crate
}

struct TutorialStep: Identifiable {
    let id: Int
    let title: String
    let body: String
    let goal: Int
    let hint: String
}

let tutorialSteps: [TutorialStep] = [
    .init(id: 0, title: "Свет в гараже", body: "Осмотри завал у ворот. Сойка оставила тебе первую партию списанной техники.", goal: 1, hint: "Мастерская → ОСМОТРЕТЬ ЗАВАЛ"),
    .init(id: 1, title: "Не мусор", body: "Разбери три кучки. Сейчас важна скорость, а не идеальный выход деталей.", goal: 3, hint: "Нажми РАЗОБРАТЬ три раза"),
    .init(id: 2, title: "По коробкам", body: "Отсортируй пять партий сырья. После сортировки появятся пригодные материалы.", goal: 5, hint: "СОРТИРОВАТЬ работает без таймера"),
    .init(id: 3, title: "Верстак", body: "Подай питание и откалибруй старый стенд. После этого откроется сборка.", goal: 1, hint: "КАЛИБРОВАТЬ ВЕРСТАК"),
    .init(id: 4, title: "Первый корпус", body: "Собери RELAY-7. Недостающие материалы можно добыть или купить.", goal: 1, hint: "Выбери RELAY-7 и нажми СОБРАТЬ"),
    .init(id: 5, title: "Проверка", body: "Прогони RELAY-7 через стенд. Клиенты принимают только проверенные устройства.", goal: 1, hint: "Шкаф → ТЕСТ"),
    .init(id: 6, title: "Первый конверт", body: "Сдай один подходящий заказ. Деньги сразу идут в кассу мастерской.", goal: 1, hint: "Заказы → СДАТЬ"),
    .init(id: 7, title: "Рынок проснулся", body: "Купи три единицы материалов. Цены фиксированы на эту смену — ждать обновления не нужно.", goal: 3, hint: "Рынок → купить любой материал ×3"),
    .init(id: 8, title: "Тихий курьер", body: "Собери COURIER / 2. Это первая сборка с катушкой и отдельным корпусом.", goal: 1, hint: "Мастерская → COURIER / 2"),
    .init(id: 9, title: "Доска заказов", body: "Закрой ещё два заказа. Новые карточки появляются сразу после сдачи.", goal: 2, hint: "Собирай, тестируй и сдавай без ожидания"),
    .init(id: 10, title: "Нормальный инструмент", body: "Подними верстак до второго уровня. Откроются более сложные корпуса.", goal: 1, hint: "Мастерская → УЛУЧШИТЬ ВЕРСТАК"),
    .init(id: 11, title: "Шкала в темноте", body: "Собери GHOST DIAL — первый прибор второго уровня.", goal: 1, hint: "Выбери GHOST DIAL"),
    .init(id: 12, title: "Без возвратов", body: "Проведи три теста любых устройств. Надёжность даёт больше репутации.", goal: 3, hint: "Шкаф → ТЕСТ"),
    .init(id: 13, title: "Красная карточка", body: "Закрой один срочный заказ. Он отмечен красным маркером и платит больше.", goal: 1, hint: "Ищи заказ со значком СРОЧНО"),
    .init(id: 14, title: "Складской лот", body: "Возьми один смешанный лот материалов. Это быстрый способ восстановить запас.", goal: 1, hint: "Рынок → СКЛАДСКОЙ ЛОТ"),
    .init(id: 15, title: "Серия", body: "Собери четыре устройства подряд. Выбирай рецепты по текущим остаткам.", goal: 4, hint: "Любые четыре сборки"),
    .init(id: 16, title: "Имя на районе", body: "Закрой четыре заказа. После каждого доска мгновенно пополняется.", goal: 4, hint: "Четыре сдачи без пауз"),
    .init(id: 17, title: "Первая смена", body: "Доведи репутацию мастерской до 12. После этого обучение закончится, но смена продолжится.", goal: 12, hint: "Репутация растёт за выполненные заказы")
]

struct GameSave: Codable {
    var credits: Int
    var reputation: Int
    var heat: Int
    var shiftMinute: Int
    var benchLevel: Int
    var benchOnline: Bool
    var inspected: Bool
    var unsortedScrap: Int
    var inventory: [String: Int]
    var devices: [String: Int]
    var tested: [String: Int]
    var tutorialIndex: Int
    var tutorialProgress: Int
    var nextOrderID: Int
    var orders: [Order]
    var totalBuilt: Int
    var totalDelivered: Int
    var assistMode: Bool
}

@MainActor
final class GameState: ObservableObject {
    @Published var inSession = false
    @Published var section: GameSection = .workshop
    @Published var selectedDevice: DeviceKind = .relay7
    @Published var credits = 80
    @Published var reputation = 0
    @Published var heat = 0
    @Published var shiftMinute = 0
    @Published var benchLevel = 1
    @Published var benchOnline = false
    @Published var inspected = false
    @Published var unsortedScrap = 0
    @Published var inventory: [String: Int] = [:]
    @Published var devices: [String: Int] = [:]
    @Published var tested: [String: Int] = [:]
    @Published var tutorialIndex = 0
    @Published var tutorialProgress = 0
    @Published var orders: [Order] = []
    @Published var nextOrderID = 1
    @Published var totalBuilt = 0
    @Published var totalDelivered = 0
    @Published var assistMode = true
    @Published var feed: [String] = []
    @Published var toast: String?

    private let saveKey = "underforge.save.v1"

    init() {
        if hasSave { load(openSession: false) }
    }

    var hasSave: Bool { UserDefaults.standard.data(forKey: saveKey) != nil }
    var currentTutorial: TutorialStep? { tutorialIndex < tutorialSteps.count ? tutorialSteps[tutorialIndex] : nil }
    var tutorialFinished: Bool { tutorialIndex >= tutorialSteps.count }
    var displayedGoal: Int { currentTutorial?.goal ?? 1 }
    var shiftClock: String {
        let total = 20 * 60 + shiftMinute
        return String(format: "%02d:%02d", (total / 60) % 24, total % 60)
    }

    func count(_ material: MaterialType) -> Int { inventory[material.rawValue, default: 0] }
    func deviceCount(_ kind: DeviceKind) -> Int { devices[kind.rawValue, default: 0] }
    func testedCount(_ kind: DeviceKind) -> Int { tested[kind.rawValue, default: 0] }

    func newGame() {
        credits = 80; reputation = 0; heat = 0; shiftMinute = 0
        benchLevel = 1; benchOnline = false; inspected = false; unsortedScrap = 0
        inventory = [:]; devices = [:]; tested = [:]
        tutorialIndex = 0; tutorialProgress = 0; nextOrderID = 1
        totalBuilt = 0; totalDelivered = 0; assistMode = true
        feed = ["20:00  Гараж открыт. На столе записка от Сойки."]
        orders = []
        seedOrders()
        section = .workshop
        selectedDevice = .relay7
        inSession = true
        save()
    }

    func continueGame() {
        load(openSession: true)
    }

    func leaveToMenu() {
        save()
        inSession = false
    }

    func inspectPile() {
        guard !inspected else { show("Завал уже осмотрен"); return }
        inspected = true
        unsortedScrap += 3
        tick(1)
        log("Нашёл три плотных кучки списанной техники.")
        register(.inspect)
    }

    func salvage() {
        if !inspected { inspectPile() }
        unsortedScrap += 2
        tick(2)
        log("Разбор: ещё две партии сырья ушли на сортировку.")
        register(.salvage)
    }

    func sortScrap() {
        guard unsortedScrap > 0 else { show("Нечего сортировать — разбери ещё одну кучку"); return }
        unsortedScrap -= 1
        let first = MaterialType.allCases.randomElement() ?? .alloy
        add(first, amount: 1)
        if Int.random(in: 0...2) == 2, let bonus = MaterialType.allCases.randomElement() { add(bonus, amount: 1) }
        tick(1)
        log("Сортировка: пригодный материал — \(first.rawValue.lowercased()).")
        register(.sort)
    }

    func calibrateBench() {
        guard !benchOnline else { show("Верстак уже в сети"); return }
        benchOnline = true
        tick(2)
        log("Верстак: питание стабильно, стенд отвечает.")
        register(.calibrate)
    }

    func canCraft(_ kind: DeviceKind) -> Bool {
        benchOnline && benchLevel >= kind.requiredBench && kind.requirements.allSatisfy { count($0.key) >= $0.value }
    }

    func craft(_ kind: DeviceKind) {
        guard benchOnline else { show("Сначала откалибруй верстак"); return }
        guard benchLevel >= kind.requiredBench else { show("Нужен верстак уровня \(kind.requiredBench)"); return }
        guard kind.requirements.allSatisfy({ count($0.key) >= $0.value }) else { show("Не хватает материалов"); return }
        for (material, amount) in kind.requirements { add(material, amount: -amount) }
        devices[kind.rawValue, default: 0] += 1
        totalBuilt += 1
        tick(kind.buildMinutes)
        log("Сборка завершена: \(kind.title). Осталось прогнать тест.")
        selectedDevice = kind
        register(.craft(kind))
    }

    func test(_ kind: DeviceKind) {
        let built = deviceCount(kind)
        let already = testedCount(kind)
        guard built > already else { show("Нет непроверенных \(kind.title)"); return }
        tested[kind.rawValue, default: 0] += 1
        tick(2)
        log("Тест \(kind.title): все каналы в зелёной зоне.")
        register(.test(kind))
    }

    func deliver(_ order: Order) {
        guard testedCount(order.device) > 0 else { show("Нужен проверенный \(order.device.title)"); return }
        devices[order.device.rawValue, default: 0] -= 1
        tested[order.device.rawValue, default: 0] -= 1
        credits += order.reward
        reputation += order.urgent ? 2 : 1
        heat = min(100, max(0, heat + (order.urgent ? 3 : 1)))
        totalDelivered += 1
        tick(2)
        orders.removeAll { $0.id == order.id }
        log("Заказ #\(order.id) закрыт. +€\(order.reward).")
        appendOrder(forceUrgent: false)
        register(.deliver(order.urgent))
    }

    func buy(_ material: MaterialType) {
        guard credits >= material.unitPrice else { show("Не хватает денег"); return }
        credits -= material.unitPrice
        add(material, amount: 1)
        tick(1)
        log("Рынок: куплен материал «\(material.rawValue)».")
        register(.buy)
    }

    func buyCrate() {
        guard credits >= 45 else { show("Лот стоит €45"); return }
        credits -= 45
        for material in MaterialType.allCases { add(material, amount: Int.random(in: 1...2)) }
        tick(2)
        log("Складской лот разобран по ящикам.")
        register(.crate)
    }

    func upgradeBench() {
        let cost = benchLevel == 1 ? 90 : 180
        guard benchLevel < 3 else { show("Верстак уже максимального уровня"); return }
        guard credits >= cost else { show("Улучшение стоит €\(cost)"); return }
        credits -= cost
        benchLevel += 1
        tick(3)
        log("Верстак улучшен до уровня \(benchLevel).")
        register(.upgrade)
    }

    func addStarterMaterialsIfStuck() {
        guard assistMode, shiftMinute >= 8, inventory.values.reduce(0, +) < 3 else { return }
        add(.alloy, amount: 2); add(.circuit, amount: 2); add(.cable, amount: 2)
        log("Помощь: Сойка оставила маленький учебный комплект материалов.")
        save()
    }

    private func add(_ material: MaterialType, amount: Int) {
        inventory[material.rawValue, default: 0] = max(0, inventory[material.rawValue, default: 0] + amount)
    }

    private func register(_ event: GameEvent) {
        guard let step = currentTutorial else { save(); return }
        var matched = false
        switch (step.id, event) {
        case (0, .inspect): matched = true
        case (1, .salvage): matched = true
        case (2, .sort): matched = true
        case (3, .calibrate): matched = true
        case (4, .craft(.relay7)): matched = true
        case (5, .test(.relay7)): matched = true
        case (6, .deliver): matched = true
        case (7, .buy): matched = true
        case (8, .craft(.courier)): matched = true
        case (9, .deliver): matched = true
        case (10, .upgrade): matched = true
        case (11, .craft(.ghostDial)): matched = true
        case (12, .test): matched = true
        case (13, .deliver(true)): matched = true
        case (14, .crate): matched = true
        case (15, .craft): matched = true
        case (16, .deliver): matched = true
        default: break
        }

        if step.id == 17 {
            tutorialProgress = min(step.goal, reputation)
            matched = true
        } else if matched {
            tutorialProgress += 1
        }

        if matched && tutorialProgress >= step.goal {
            tutorialIndex += 1
            tutorialProgress = 0
            if tutorialIndex == 13 && !orders.contains(where: { $0.urgent }) { appendOrder(forceUrgent: true) }
            if tutorialIndex < tutorialSteps.count {
                show("НОВАЯ ЦЕЛЬ: \(tutorialSteps[tutorialIndex].title)")
            } else {
                show("ПЕРВАЯ СМЕНА ЗАВЕРШЕНА — МАСТЕРСКАЯ ОТКРЫТА")
                log("Обучение закончено. Доска заказов остаётся активной без ограничений.")
            }
        }
        addStarterMaterialsIfStuck()
        save()
    }

    private func tick(_ minutes: Int) {
        shiftMinute += minutes
        if heat > 0 && shiftMinute % 10 == 0 { heat -= 1 }
    }

    private func log(_ message: String) {
        feed.insert("\(shiftClock)  \(message)", at: 0)
        if feed.count > 18 { feed.removeLast() }
    }

    private func show(_ message: String) {
        toast = message
        Task { @MainActor in
            try? await Task.sleep(for: .seconds(2.2))
            if self.toast == message { self.toast = nil }
        }
    }

    private func seedOrders() {
        orders = [
            Order(id: 1, client: "Сойка", device: .relay7, reward: 84, urgent: false, note: "Первая проверочная партия"),
            Order(id: 2, client: "Курьер 9", device: .courier, reward: 122, urgent: false, note: "Заберут у ворот"),
            Order(id: 3, client: "Радиорынок 14", device: .relay7, reward: 108, urgent: true, note: "Нужна быстрая проверка")
        ]
        nextOrderID = 4
    }

    private func appendOrder(forceUrgent: Bool) {
        let unlocked = DeviceKind.allCases.filter { $0.requiredBench <= benchLevel }
        let kind = unlocked.randomElement() ?? .relay7
        let clients = ["Сойка", "Радиорынок 14", "Северный склад", "Курьер 9", "Ломбард «Шум»", "Мастер К."]
        let notes = ["Корпус без царапин", "Нужна быстрая проверка", "Без упаковки", "Обычная комплектация", "Проверить дважды", "Заберут у ворот"]
        let urgent = forceUrgent || Int.random(in: 0...4) == 0
        let reward = kind.baseValue + (urgent ? kind.baseValue / 3 : Int.random(in: 0...20))
        orders.append(Order(id: nextOrderID, client: clients.randomElement()!, device: kind, reward: reward, urgent: urgent, note: notes.randomElement()!))
        nextOrderID += 1
    }

    func save() {
        let payload = GameSave(
            credits: credits, reputation: reputation, heat: heat, shiftMinute: shiftMinute,
            benchLevel: benchLevel, benchOnline: benchOnline, inspected: inspected,
            unsortedScrap: unsortedScrap, inventory: inventory, devices: devices, tested: tested,
            tutorialIndex: tutorialIndex, tutorialProgress: tutorialProgress, nextOrderID: nextOrderID,
            orders: orders, totalBuilt: totalBuilt, totalDelivered: totalDelivered, assistMode: assistMode
        )
        if let data = try? JSONEncoder().encode(payload) { UserDefaults.standard.set(data, forKey: saveKey) }
    }

    private func load(openSession: Bool) {
        guard let data = UserDefaults.standard.data(forKey: saveKey), let p = try? JSONDecoder().decode(GameSave.self, from: data) else { return }
        credits = p.credits; reputation = p.reputation; heat = p.heat; shiftMinute = p.shiftMinute
        benchLevel = p.benchLevel; benchOnline = p.benchOnline; inspected = p.inspected
        unsortedScrap = p.unsortedScrap; inventory = p.inventory; devices = p.devices; tested = p.tested
        tutorialIndex = p.tutorialIndex; tutorialProgress = p.tutorialProgress; nextOrderID = p.nextOrderID
        orders = p.orders; totalBuilt = p.totalBuilt; totalDelivered = p.totalDelivered; assistMode = p.assistMode
        if orders.isEmpty { seedOrders() }
        feed = ["\(shiftClock)  Смена восстановлена из локального сохранения."]
        inSession = openSession
    }
}

export type Localized = { en: string; th: string };

export type Example = {
    id: string;
    label: Localized;
    lines: string[];
};

export type ExampleGroup = {
    title: Localized;
    level: 1 | 2 | 3;
    examples: Example[];
};

export const EXAMPLE_GROUPS: ExampleGroup[] = [
    {
        title: { en: "Basics", th: "พื้นฐาน" },
        level: 1,
        examples: [
            { id: "add", label: { en: "Add", th: "บวก" }, lines: ["1 + 1 ="] },
            {
                id: "parentheses",
                label: { en: "Parentheses", th: "วงเล็บ" },
                lines: ["((2 + 3) * 4) / 5 ="],
            },
            {
                id: "powers",
                label: { en: "Powers", th: "ยกกำลัง" },
                lines: ["2 ^ 10 ="],
            },
            {
                id: "factorial",
                label: { en: "Factorial", th: "แฟกทอเรียล" },
                lines: ["10! ="],
            },
        ],
    },
    {
        title: { en: "Percentages", th: "เปอร์เซ็นต์" },
        level: 1,
        examples: [
            {
                id: "tip",
                label: { en: "Tip", th: "ทิป" },
                lines: ["15% of 86 ="],
            },
            {
                id: "sale-price",
                label: { en: "Sale price", th: "ราคาลด" },
                lines: ["20% off 1,499 ="],
            },
            {
                id: "add-vat",
                label: { en: "Add VAT", th: "บวก VAT" },
                lines: ["1,200 + 7% ="],
            },
        ],
    },
    {
        title: { en: "Units", th: "หน่วย" },
        level: 2,
        examples: [
            {
                id: "distance",
                label: { en: "Distance", th: "ระยะทาง" },
                lines: ["5 km in miles ="],
            },
            {
                id: "cooking",
                label: { en: "Cooking", th: "ทำอาหาร" },
                lines: ["350 f in c ="],
            },
            {
                id: "storage",
                label: { en: "Storage", th: "พื้นที่เก็บข้อมูล" },
                lines: ["1.5 GB in MB ="],
            },
        ],
    },
    {
        title: { en: "Money", th: "เงิน" },
        level: 2,
        examples: [
            {
                id: "convert",
                label: { en: "Convert", th: "แปลงสกุลเงิน" },
                lines: ["100 usd in thb ="],
            },
            {
                id: "mixed-currencies",
                label: { en: "Mixed currencies", th: "หลายสกุลเงิน" },
                lines: ["((1 + 1) in usd) + 3 thb ="],
            },
            {
                id: "split-bill",
                label: { en: "Split a bill", th: "หารค่าอาหาร" },
                lines: [
                    "dinner = 3,450 thb",
                    "tip = 10%",
                    "(dinner + tip) / 4 =",
                ],
            },
        ],
    },
    {
        title: { en: "Dates", th: "วันที่" },
        level: 2,
        examples: [
            {
                id: "in-three-days",
                label: { en: "In three days", th: "อีกสามวัน" },
                lines: ["today + 3 days ="],
            },
            {
                id: "days-until",
                label: { en: "Days until", th: "อีกกี่วัน" },
                lines: ["25 Dec 2026 - today ="],
            },
            {
                id: "next-friday",
                label: { en: "Next Friday", th: "ศุกร์หน้า" },
                lines: ["next friday ="],
            },
        ],
    },
    {
        title: { en: "Lists", th: "รายการ" },
        level: 3,
        examples: [
            {
                id: "monthly-budget",
                label: { en: "Monthly budget", th: "งบรายเดือน" },
                lines: [
                    "rent 1,200 usd",
                    "food 400 usd",
                    "travel 9,000 thb",
                    "sum =",
                ],
            },
            {
                id: "average",
                label: { en: "Average", th: "ค่าเฉลี่ย" },
                lines: ["82", "91", "77", "average ="],
            },
        ],
    },
    {
        title: { en: "Series", th: "อนุกรม" },
        level: 3,
        examples: [
            {
                id: "arithmetic-series",
                label: { en: "Arithmetic series", th: "อนุกรมเลขคณิต" },
                lines: ["1 + 2 + 3 + ... + 7 ="],
            },
            {
                id: "geometric-series",
                label: { en: "Geometric series", th: "อนุกรมเรขาคณิต" },
                lines: ["geo(3, 2, 10) ="],
            },
            {
                id: "infinite-series",
                label: { en: "Infinite series", th: "อนุกรมอนันต์" },
                lines: ["1 + 1/2 + 1/4 + ... ="],
            },
            {
                id: "savings-plan",
                label: { en: "Savings plan", th: "แผนออมเงิน" },
                lines: [
                    "deposit = 1,000 usd",
                    "growth = 5%",
                    "geo(deposit, 1 + growth, 10) =",
                ],
            },
            {
                id: "sigma",
                label: { en: "Sigma", th: "ซิกมา" },
                lines: ["sum(k, 1, 100, k) ="],
            },
            {
                id: "mortgage",
                label: { en: "Mortgage", th: "ผ่อนบ้าน" },
                lines: [
                    "principal = 3,500,000 thb",
                    "r = 5.5% / 12",
                    "n = 360",
                    "principal * r / (1 - (1 + r) ^ -n) =",
                ],
            },
        ],
    },
];

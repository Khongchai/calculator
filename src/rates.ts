export type RateTable = {
    fetchedAt: number;
    unitsPerUsd: Record<string, number>;
};

export const fetchRates = async (): Promise<RateTable | null> => {
    const fetchJson = async (url: string): Promise<unknown> => {
        const response = await fetch(url);
        if (!response.ok) throw new Error(`${url} returned ${response.status}`);
        return response.json();
    };

    const [fiat, gold, silver, crypto] = await Promise.allSettled([
        fetchJson("https://open.er-api.com/v6/latest/USD"),
        fetchJson("https://api.gold-api.com/price/XAU"),
        fetchJson("https://api.gold-api.com/price/XAG"),
        fetchJson(
            "https://api.coingecko.com/api/v3/simple/price?ids=bitcoin,ethereum,solana&vs_currencies=usd"
        ),
    ]);

    const unitsPerUsd: Record<string, number> = {};

    if (fiat.status === "fulfilled") {
        const rates = (fiat.value as { rates?: Record<string, number> }).rates;
        for (const [code, value] of Object.entries(rates ?? {})) {
            if (typeof value === "number" && value > 0) {
                unitsPerUsd[code] = value;
            }
        }
    }

    for (const [code, result] of [
        ["XAU", gold],
        ["XAG", silver],
    ] as const) {
        if (result.status !== "fulfilled") continue;
        const price = (result.value as { price?: number }).price;
        if (typeof price === "number" && price > 0) {
            unitsPerUsd[code] = 1 / price;
        }
    }

    if (crypto.status === "fulfilled") {
        const prices = crypto.value as Record<string, { usd?: number }>;
        for (const [code, id] of [
            ["BTC", "bitcoin"],
            ["ETH", "ethereum"],
            ["SOL", "solana"],
        ] as const) {
            const price = prices[id]?.usd;
            if (typeof price === "number" && price > 0) {
                unitsPerUsd[code] = 1 / price;
            }
        }
    }

    if (Object.keys(unitsPerUsd).length === 0) return null;
    unitsPerUsd.USD = 1;
    return { fetchedAt: Date.now(), unitsPerUsd };
};

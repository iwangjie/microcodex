export const agent = {
  id: "microcodex",
  name: "MicroCodex",
  effort: true,
  bin: "microcodex-magpie",
  dir: "~/.config/microcodex",
  config: "~/.config/microcodex/magpie.json",
  model: "model",
  notice: "运行 microcodex-magpie 使用所选模型。已打开的会话需要重启。",
}

export function connect({ gateway, models }) {
  if (!/^http:\/\/127\.0\.0\.1:\d+\/v1$/.test(gateway.v1)) {
    throw new Error("MicroCodex 需要本机 HTTP 网关 127.0.0.1。")
  }
  return {
    endpoint: `${gateway.v1}/responses`,
    apiKey: gateway.key,
    models: models.filter(model => model.context > 0).map(model => ({
      slug: model.id,
      context_window: model.context,
    })),
  }
}

predicate gecode_neural_net(
  array[int] of var float: inputs, array[int] of int: input_id,
  array[int] of var float: outputs, array[int] of int: output_id,
  array[int] of float: bias, array[int] of float: edge_weight,
  array[int] of int: edge_parent, array[int] of int: first_edge,
  int: node_offset, int: edge_offset, int: neuron_type);

predicate fzn_neural_net(
  array[int] of var float: inputs, array[int] of int: input_id,
  array[int] of var float: outputs, array[int] of int: output_id,
  array[int] of float: bias, array[int] of float: edge_weight,
  array[int] of int: edge_parent, array[int] of int: first_edge,
  NEURON_TYPE: neuron_type) =
  gecode_neural_net(inputs,input_id,outputs,output_id,bias,edge_weight,
    edge_parent,first_edge,min(index_set(bias)),min(index_set(edge_weight)),
    enum2int(neuron_type));
